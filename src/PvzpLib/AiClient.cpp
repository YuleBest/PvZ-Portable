/*
 * AI 推荐阵容实现：HTTP/HTTPS 客户端、JSON 解析、工作线程。
 *
 * 平台：POSIX（Linux / macOS / Android / iOS）。Windows 与 Emscripten 下
 * StartRequest 直接返回失败，与 WebControl 的平台限制一致。
 */

#include "AiClient.h"

#include "Lineup.h"
#include "PvzpDebug.h"

#include <algorithm>
#include <chrono>
#include <cstring>
#include <format>
#include <map>
#include <string>
#include <string_view>
#include <vector>

#if defined(__EMSCRIPTEN__) || defined(_WIN32)
#define PVZP_AICLIENT_DISABLED 1
#else
#define PVZP_AICLIENT_DISABLED 0

#include <arpa/inet.h>
#include <netdb.h>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <poll.h>
#include <sys/socket.h>
#include <unistd.h>

#include <openssl/err.h>
#include <openssl/ssl.h>
#endif

namespace
{
	// ---- 最小 JSON 解析器 ----
	// 项目没有 JSON 库，AI 响应需要两层解析（外层 OpenAI 结构 + 内层推荐内容），
	// 所以这里实现一个递归下降解析器：支持对象/数组/字符串/数字/布尔/null，
	// 处理 \" \\ \n \uXXXX 转义，并限制嵌套深度与字符串长度防止恶意输入。

	struct JsonValue
	{
		enum class Type { Null, Bool, Number, String, Array, Object };

		Type								mType = Type::Null;
		bool								mBool = false;
		double								mNumber = 0.0;
		std::string							mString;
		std::vector<JsonValue>				mArray;
		std::map<std::string, JsonValue>	mObject;

		bool IsNull() const { return mType == Type::Null; }
		bool IsString() const { return mType == Type::String; }
		bool IsArray() const { return mType == Type::Array; }
		bool IsObject() const { return mType == Type::Object; }

		const JsonValue* Find(const std::string& theKey) const
		{
			if (mType != Type::Object)
				return nullptr;
			auto anItr = mObject.find(theKey);
			return anItr == mObject.end() ? nullptr : &anItr->second;
		}
	};

	constexpr int	kMaxJsonDepth = 32;
	constexpr size_t	kMaxJsonBytes = 4 * 1024 * 1024;

	class JsonParser
	{
	public:
		explicit JsonParser(std::string_view theText) : mText(theText) {}

		bool Parse(JsonValue& theOut)
		{
			SkipSpace();
			if (!ParseValue(theOut, 0))
				return false;
			SkipSpace();
			return true;
		}

	private:
		void SkipSpace()
		{
			while (mPos < mText.size())
			{
				char aChar = mText[mPos];
				if (aChar == ' ' || aChar == '\t' || aChar == '\n' || aChar == '\r')
					mPos++;
				else
					break;
			}
		}

		bool Match(char theChar)
		{
			SkipSpace();
			if (mPos < mText.size() && mText[mPos] == theChar)
			{
				mPos++;
				return true;
			}
			return false;
		}

		bool ParseLiteral(std::string_view theLiteral)
		{
			if (mText.substr(mPos, theLiteral.size()) == theLiteral)
			{
				mPos += theLiteral.size();
				return true;
			}
			return false;
		}

		// UTF-16 码点转 UTF-8（处理 \uXXXX 与代理对）
		static void AppendUtf8(std::string& theOut, unsigned int theCodePoint)
		{
			if (theCodePoint < 0x80)
				theOut += static_cast<char>(theCodePoint);
			else if (theCodePoint < 0x800)
			{
				theOut += static_cast<char>(0xC0 | (theCodePoint >> 6));
				theOut += static_cast<char>(0x80 | (theCodePoint & 0x3F));
			}
			else if (theCodePoint < 0x10000)
			{
				theOut += static_cast<char>(0xE0 | (theCodePoint >> 12));
				theOut += static_cast<char>(0x80 | ((theCodePoint >> 6) & 0x3F));
				theOut += static_cast<char>(0x80 | (theCodePoint & 0x3F));
			}
			else
			{
				theOut += static_cast<char>(0xF0 | (theCodePoint >> 18));
				theOut += static_cast<char>(0x80 | ((theCodePoint >> 12) & 0x3F));
				theOut += static_cast<char>(0x80 | ((theCodePoint >> 6) & 0x3F));
				theOut += static_cast<char>(0x80 | (theCodePoint & 0x3F));
			}
		}

		bool ParseHex4(unsigned int& theOut)
		{
			if (mPos + 4 > mText.size())
				return false;
			theOut = 0;
			for (int i = 0; i < 4; i++)
			{
				char aChar = mText[mPos++];
				theOut <<= 4;
				if (aChar >= '0' && aChar <= '9')
					theOut |= static_cast<unsigned int>(aChar - '0');
				else if (aChar >= 'a' && aChar <= 'f')
					theOut |= static_cast<unsigned int>(aChar - 'a' + 10);
				else if (aChar >= 'A' && aChar <= 'F')
					theOut |= static_cast<unsigned int>(aChar - 'A' + 10);
				else
					return false;
			}
			return true;
		}

		bool ParseString(std::string& theOut)
		{
			if (!Match('"'))
				return false;
			theOut.clear();
			while (mPos < mText.size())
			{
				char aChar = mText[mPos++];
				if (aChar == '"')
					return true;
				if (aChar != '\\')
				{
					theOut += aChar;
					continue;
				}
				if (mPos >= mText.size())
					return false;
				char anEsc = mText[mPos++];
				switch (anEsc)
				{
				case '"':	theOut += '"'; break;
				case '\\':	theOut += '\\'; break;
				case '/':	theOut += '/'; break;
				case 'b':	theOut += '\b'; break;
				case 'f':	theOut += '\f'; break;
				case 'n':	theOut += '\n'; break;
				case 'r':	theOut += '\r'; break;
				case 't':	theOut += '\t'; break;
				case 'u':
				{
					unsigned int aCode = 0;
					if (!ParseHex4(aCode))
						return false;
					// 高位代理：需要再读一个 \uXXXX 低位代理
					if (aCode >= 0xD800 && aCode <= 0xDBFF && mPos + 1 < mText.size() &&
						mText[mPos] == '\\' && mText[mPos + 1] == 'u')
					{
						mPos += 2;
						unsigned int aLow = 0;
						if (!ParseHex4(aLow))
							return false;
						if (aLow >= 0xDC00 && aLow <= 0xDFFF)
							aCode = 0x10000 + ((aCode - 0xD800) << 10) + (aLow - 0xDC00);
					}
					AppendUtf8(theOut, aCode);
					break;
				}
				default:
					return false;
				}
				if (theOut.size() > kMaxJsonBytes)
					return false;
			}
			return false;	// 字符串未闭合
		}

		bool ParseValue(JsonValue& theOut, int theDepth)
		{
			if (theDepth > kMaxJsonDepth)
				return false;
			SkipSpace();
			if (mPos >= mText.size())
				return false;

			char aChar = mText[mPos];
			if (aChar == '{')
			{
				mPos++;
				theOut.mType = JsonValue::Type::Object;
				if (Match('}'))
					return true;
				while (true)
				{
					SkipSpace();
					std::string aKey;
					if (!ParseString(aKey))
						return false;
					if (!Match(':'))
						return false;
					JsonValue aVal;
					if (!ParseValue(aVal, theDepth + 1))
						return false;
					theOut.mObject[aKey] = std::move(aVal);
					if (Match(','))
						continue;
					if (Match('}'))
						return true;
					return false;
				}
			}
			if (aChar == '[')
			{
				mPos++;
				theOut.mType = JsonValue::Type::Array;
				if (Match(']'))
					return true;
				while (true)
				{
					JsonValue aVal;
					if (!ParseValue(aVal, theDepth + 1))
						return false;
					theOut.mArray.push_back(std::move(aVal));
					if (Match(','))
						continue;
					if (Match(']'))
						return true;
					return false;
				}
			}
			if (aChar == '"')
			{
				theOut.mType = JsonValue::Type::String;
				return ParseString(theOut.mString);
			}
			if (ParseLiteral("true"))
			{
				theOut.mType = JsonValue::Type::Bool;
				theOut.mBool = true;
				return true;
			}
			if (ParseLiteral("false"))
			{
				theOut.mType = JsonValue::Type::Bool;
				theOut.mBool = false;
				return true;
			}
			if (ParseLiteral("null"))
			{
				theOut.mType = JsonValue::Type::Null;
				return true;
			}

			// 数字
			size_t aStart = mPos;
			if (mPos < mText.size() && (mText[mPos] == '-' || mText[mPos] == '+'))
				mPos++;
			while (mPos < mText.size())
			{
				char c = mText[mPos];
				if ((c >= '0' && c <= '9') || c == '.' || c == 'e' || c == 'E' || c == '-' || c == '+')
					mPos++;
				else
					break;
			}
			if (mPos == aStart)
				return false;
			try
			{
				theOut.mType = JsonValue::Type::Number;
				theOut.mNumber = std::stod(std::string(mText.substr(aStart, mPos - aStart)));
			}
			catch (...)
			{
				return false;
			}
			return true;
		}

		std::string_view	mText;
		size_t				mPos = 0;
	};

	// 去掉模型输出里的 markdown 代码围栏。实测模型有时会返回 ```json ... ```，
	// 直接解析会失败
	std::string StripMarkdownFence(std::string_view theText)
	{
		size_t aStart = theText.find("```");
		if (aStart == std::string_view::npos)
			return std::string(theText);

		// 跳过围栏行（含可能的 json 标记）
		size_t aContentStart = theText.find('\n', aStart);
		if (aContentStart == std::string_view::npos)
			return std::string(theText);
		aContentStart++;

		size_t aEnd = theText.find("```", aContentStart);
		if (aEnd == std::string_view::npos)
			return std::string(theText.substr(aContentStart));

		return std::string(theText.substr(aContentStart, aEnd - aContentStart));
	}

	// 从可能带前后杂质的文本里截出最外层的 JSON 对象/数组
	std::string_view ExtractJsonBlock(std::string_view theText)
	{
		size_t aObj = theText.find('{');
		size_t aArr = theText.find('[');
		size_t aStart = std::min(aObj, aArr);
		if (aStart == std::string_view::npos)
			return {};

		char anOpen = theText[aStart];
		char aClose = (anOpen == '{') ? '}' : ']';
		size_t aEnd = theText.rfind(aClose);
		if (aEnd == std::string_view::npos || aEnd <= aStart)
			return {};
		return theText.substr(aStart, aEnd - aStart + 1);
	}

#if !PVZP_AICLIENT_DISABLED
	struct ParsedUrl
	{
		bool		mHttps = false;
		std::string	mHost;
		int			mPort = 80;
		std::string	mPath = "/";
	};

	bool ParseUrl(const std::string& theUrl, ParsedUrl& theOut, std::string& theError)
	{
		std::string aRest = theUrl;
		if (aRest.rfind("https://", 0) == 0)
		{
			theOut.mHttps = true;
			theOut.mPort = 443;
			aRest = aRest.substr(8);
		}
		else if (aRest.rfind("http://", 0) == 0)
		{
			theOut.mHttps = false;
			theOut.mPort = 80;
			aRest = aRest.substr(7);
		}
		else
		{
			theError = "URL 必须以 http:// 或 https:// 开头";
			return false;
		}

		size_t aSlash = aRest.find('/');
		std::string aHostPort = (aSlash == std::string::npos) ? aRest : aRest.substr(0, aSlash);
		if (aSlash != std::string::npos)
			theOut.mPath = aRest.substr(aSlash);

		size_t aColon = aHostPort.rfind(':');
		// 排除 IPv6 字面量里的冒号
		if (aColon != std::string::npos && aHostPort.find(']') == std::string::npos)
		{
			theOut.mHost = aHostPort.substr(0, aColon);
			try
			{
				theOut.mPort = std::stoi(aHostPort.substr(aColon + 1));
			}
			catch (...)
			{
				theError = "URL 端口无效";
				return false;
			}
		}
		else
		{
			theOut.mHost = aHostPort;
		}

		if (theOut.mHost.empty())
		{
			theError = "URL 缺少主机名";
			return false;
		}
		// 去掉尾部斜杠后拼接固定路径，避免出现 //chat/completions
		while (theOut.mPath.size() > 1 && theOut.mPath.back() == '/')
			theOut.mPath.pop_back();
		theOut.mPath += "/chat/completions";
		return true;
	}
#endif
}

AiClient::~AiClient()
{
	Stop();
}

void AiClient::Stop()
{
	mStopRequested.store(true);
	if (mThread.joinable())
		mThread.join();
}

void AiClient::WaitIdle()
{
	// 等待当前请求结束（轮询而非阻塞等待，便于 Stop 打断）
	while (mBusy.load() && !mStopRequested.load())
		std::this_thread::sleep_for(std::chrono::milliseconds(50));
}

std::string AiClient::GetResult()
{
	std::lock_guard<std::mutex> aLock(mResultMutex);
	return mResult;
}

std::string AiClient::GetReasoning()
{
	std::lock_guard<std::mutex> aLock(mResultMutex);
	return mReasoning;
}

std::string AiClient::GetError()
{
	std::lock_guard<std::mutex> aLock(mResultMutex);
	return mError;
}

std::string AiClient::BuildRequestBody(const AiConfig& theConfig, const std::string& theLineupJson) const
{
	// 系统提示：要求只返回 JSON，并说明字段含义
	std::string aSystem =
		"你是《植物大战僵尸》专家。玩家会给你本局数据，请推荐植物阵容。\n"
		"必须只输出一个 JSON 对象，不要任何解释文字，不要 markdown 代码块。\n"
		"格式：{\"plants\":[{\"id\":<植物id数字>,\"reason\":\"选它的理由\"}],\"summary\":\"整体策略说明\"}\n"
		"要求：\n"
		"1. plants 的数量必须等于槽位数，用植物 id 数字（对应数据里的 id 字段），不要用名称\n"
		"2. 同一个 id 只能出现一次\n"
		"3. reason 用中文，简明说明为什么选它（结合本局僵尸特点）\n"
		"4. summary 用中文，说明整体打法思路\n"
		"5. 只能从「可选植物」列表里选，不能选列表外的植物";

	std::string aUser = "本局数据（JSON）：\n" + theLineupJson +
		"\n\n请根据以上数据，推荐 " + std::to_string(0) + " 株植物。";	// 槽位数从数据里读

	std::string aBody = "{";
	aBody += std::format("\"model\":\"{}\"", PvzpJsonEscape(theConfig.mModel));
	aBody += ",\"messages\":[";
	aBody += std::format("{{\"role\":\"system\",\"content\":\"{}\"}}", PvzpJsonEscape(aSystem));
	aBody += ",";
	aBody += std::format("{{\"role\":\"user\",\"content\":\"{}\"}}", PvzpJsonEscape(aUser));
	aBody += "]";
	aBody += ",\"temperature\":0.7";
	if (!theConfig.mEffort.empty())
		aBody += std::format(",\"reasoning_effort\":\"{}\"", PvzpJsonEscape(theConfig.mEffort));
	aBody += "}";
	return aBody;
}

bool AiClient::StartRequest(const AiConfig& theConfig, const std::string& theLineupJson)
{
	if (mBusy.load())
		return false;
	if (theConfig.mBaseUrl.empty() || theConfig.mApiKey.empty() || theConfig.mModel.empty())
		return false;

	{
		std::lock_guard<std::mutex> aLock(mTaskMutex);
		mTaskConfig = theConfig;
		mTaskLineup = theLineupJson;
		mHasTask = true;
	}
	{
		std::lock_guard<std::mutex> aLock(mResultMutex);
		mResult.clear();
		mReasoning.clear();
		mError.clear();
	}

	mBusy.store(true);
	mStatus.store(static_cast<int>(AiStatus::RUNNING));

	// 首次请求时才创建线程
	if (!mThread.joinable())
	{
		mStopRequested.store(false);
		mThread = std::thread(&AiClient::WorkerLoop, this);
	}
	return true;
}

void AiClient::WorkerLoop()
{
	while (!mStopRequested.load())
	{
		AiConfig aConfig;
		std::string aLineup;
		{
			std::lock_guard<std::mutex> aLock(mTaskMutex);
			if (!mHasTask)
			{
				// 没任务，短暂等待
				aLineup.clear();
			}
			else
			{
				aConfig = mTaskConfig;
				aLineup = mTaskLineup;
				mHasTask = false;
			}
		}

		if (aLineup.empty())
		{
			std::this_thread::sleep_for(std::chrono::milliseconds(100));
			continue;
		}

		std::string aResponse;
		std::string anError;
		bool aOk = DoHttpPost(aConfig, BuildRequestBody(aConfig, aLineup), aResponse, anError);

		if (!aOk)
		{
			std::lock_guard<std::mutex> aLock(mResultMutex);
			mError = anError;
			mStatus.store(static_cast<int>(AiStatus::ERROR));
			mBusy.store(false);
			continue;
		}

		// ---- 解析外层 OpenAI 响应 ----
		JsonValue aRoot;
		JsonParser aParser(aResponse);
		if (!aParser.Parse(aRoot) || !aRoot.IsObject())
		{
			std::lock_guard<std::mutex> aLock(mResultMutex);
			mError = "AI 响应不是合法 JSON：" + aResponse.substr(0, 200);
			mStatus.store(static_cast<int>(AiStatus::ERROR));
			mBusy.store(false);
			continue;
		}

		// 错误响应：{"error":{"message":"..."}}
		if (const JsonValue* anErr = aRoot.Find("error"))
		{
			std::string aMsg = "AI 接口返回错误";
			if (const JsonValue* aMsgVal = anErr->Find("message"))
				if (aMsgVal->IsString())
					aMsg = aMsgVal->mString;
			std::lock_guard<std::mutex> aLock(mResultMutex);
			mError = aMsg;
			mStatus.store(static_cast<int>(AiStatus::ERROR));
			mBusy.store(false);
			continue;
		}

		const JsonValue* aChoices = aRoot.Find("choices");
		if (!aChoices || !aChoices->IsArray() || aChoices->mArray.empty())
		{
			std::lock_guard<std::mutex> aLock(mResultMutex);
			mError = "AI 响应缺少 choices 字段";
			mStatus.store(static_cast<int>(AiStatus::ERROR));
			mBusy.store(false);
			continue;
		}

		const JsonValue* aMessage = aChoices->mArray[0].Find("message");
		if (!aMessage || !aMessage->IsObject())
		{
			std::lock_guard<std::mutex> aLock(mResultMutex);
			mError = "AI 响应缺少 message 字段";
			mStatus.store(static_cast<int>(AiStatus::ERROR));
			mBusy.store(false);
			continue;
		}

		std::string aContent;
		if (const JsonValue* aContentVal = aMessage->Find("content"))
			if (aContentVal->IsString())
				aContent = aContentVal->mString;

		std::string aReasoning;
		if (const JsonValue* aReasonVal = aMessage->Find("reasoning_content"))
			if (aReasonVal->IsString())
				aReasoning = aReasonVal->mString;

		// ---- 解析内层推荐 JSON（容错 markdown 围栏与前后杂质）----
		std::string aClean = StripMarkdownFence(aContent);
		std::string_view aBlock = ExtractJsonBlock(aClean);
		if (aBlock.empty())
			aBlock = aClean;

		JsonValue aInner;
		JsonParser anInnerParser(aBlock);
		if (!anInnerParser.Parse(aInner) || !aInner.IsObject())
		{
			std::lock_guard<std::mutex> aLock(mResultMutex);
			mError = "AI 推荐内容不是合法 JSON：" + aContent.substr(0, 300);
			mStatus.store(static_cast<int>(AiStatus::ERROR));
			mBusy.store(false);
			continue;
		}

		// 重新组装成干净的 JSON 给前端，避免把模型原文直接透出
		std::string aOut = "{\"plants\":[";
		const JsonValue* aPlants = aInner.Find("plants");
		bool aFirst = true;
		if (aPlants && aPlants->IsArray())
		{
			for (const JsonValue& aPlant : aPlants->mArray)
			{
				const JsonValue* anId = aPlant.Find("id");
				const JsonValue* aReason = aPlant.Find("reason");
				if (!anId || anId->mType != JsonValue::Type::Number)
					continue;
				if (!aFirst)
					aOut += ",";
				aFirst = false;
				aOut += std::format("{{\"id\":{},\"reason\":\"{}\"}}",
					static_cast<int>(anId->mNumber),
					PvzpJsonEscape(aReason && aReason->IsString() ? aReason->mString : ""));
			}
		}
		aOut += "]";
		if (const JsonValue* aSummary = aInner.Find("summary"))
			if (aSummary->IsString())
				aOut += std::format(",\"summary\":\"{}\"", PvzpJsonEscape(aSummary->mString));
		aOut += "}";

		{
			std::lock_guard<std::mutex> aLock(mResultMutex);
			mResult = aOut;
			mReasoning = aReasoning;
			mStatus.store(static_cast<int>(AiStatus::DONE));
		}
		mBusy.store(false);
	}
}

bool AiClient::DoHttpPost(const AiConfig& theConfig, const std::string& theBody,
	std::string& theResponse, std::string& theError)
{
#if PVZP_AICLIENT_DISABLED
	(void)theConfig;
	(void)theBody;
	theError = "当前平台不支持 AI 推荐";
	return false;
#else
	ParsedUrl aUrl;
	if (!ParseUrl(theConfig.mBaseUrl, aUrl, theError))
		return false;

	// ---- DNS ----
	addrinfo aHints{};
	aHints.ai_family = AF_UNSPEC;
	aHints.ai_socktype = SOCK_STREAM;
	addrinfo* aRes = nullptr;
	std::string aPortStr = std::to_string(aUrl.mPort);
	if (getaddrinfo(aUrl.mHost.c_str(), aPortStr.c_str(), &aHints, &aRes) != 0 || !aRes)
	{
		theError = "无法解析主机名：" + aUrl.mHost;
		return false;
	}

	int aFd = -1;
	for (addrinfo* aPtr = aRes; aPtr; aPtr = aPtr->ai_next)
	{
		aFd = ::socket(aPtr->ai_family, aPtr->ai_socktype, aPtr->ai_protocol);
		if (aFd < 0)
			continue;
		if (::connect(aFd, aPtr->ai_addr, aPtr->ai_addrlen) == 0)
			break;
		::close(aFd);
		aFd = -1;
	}
	freeaddrinfo(aRes);
	if (aFd < 0)
	{
		theError = "无法连接 " + aUrl.mHost + ":" + aPortStr;
		return false;
	}

	// 超时：AI 响应可能十几秒，留足余量
	timeval aTimeout{};
	aTimeout.tv_sec = 90;
	::setsockopt(aFd, SOL_SOCKET, SO_RCVTIMEO, &aTimeout, sizeof(aTimeout));
	::setsockopt(aFd, SOL_SOCKET, SO_SNDTIMEO, &aTimeout, sizeof(aTimeout));

	SSL_CTX* aCtx = nullptr;
	SSL* aSsl = nullptr;
	if (aUrl.mHttps)
	{
		aCtx = SSL_CTX_new(TLS_client_method());
		if (!aCtx)
		{
			::close(aFd);
			theError = "无法创建 TLS 上下文";
			return false;
		}
		// 必须验证证书链与主机名，不能关闭校验
		SSL_CTX_set_default_verify_paths(aCtx);
		SSL_CTX_set_verify(aCtx, SSL_VERIFY_PEER, nullptr);

		aSsl = SSL_new(aCtx);
		SSL_set_fd(aSsl, aFd);
		SSL_set_tlsext_host_name(aSsl, aUrl.mHost.c_str());
		SSL_set1_host(aSsl, aUrl.mHost.c_str());
		if (SSL_connect(aSsl) != 1)
		{
			std::string aMsg = "TLS 握手失败";
			char aBuf[256];
			ERR_error_string_n(ERR_get_error(), aBuf, sizeof(aBuf));
			aMsg += std::string("：") + aBuf;
			SSL_free(aSsl);
			SSL_CTX_free(aCtx);
			::close(aFd);
			theError = aMsg;
			return false;
		}
	}

	// ---- 发送请求 ----
	std::string aRequest = "POST " + aUrl.mPath + " HTTP/1.1\r\n";
	aRequest += "Host: " + aUrl.mHost + "\r\n";
	aRequest += "Authorization: Bearer " + theConfig.mApiKey + "\r\n";
	aRequest += "Content-Type: application/json\r\n";
	aRequest += "Content-Length: " + std::to_string(theBody.size()) + "\r\n";
	aRequest += "Accept: application/json\r\n";
	aRequest += "Connection: close\r\n";
	aRequest += "\r\n";
	aRequest += theBody;

	size_t aSent = 0;
	while (aSent < aRequest.size())
	{
		ssize_t aWrite = aUrl.mHttps
			? SSL_write(aSsl, aRequest.data() + aSent, static_cast<int>(aRequest.size() - aSent))
			: ::send(aFd, aRequest.data() + aSent, aRequest.size() - aSent, 0);
		if (aWrite <= 0)
		{
			if (aSsl) { SSL_free(aSsl); SSL_CTX_free(aCtx); }
			::close(aFd);
			theError = "发送请求失败";
			return false;
		}
		aSent += static_cast<size_t>(aWrite);
	}

	// ---- 读取响应 ----
	std::string aRaw;
	char aBuffer[8192];
	while (aRaw.size() < kMaxJsonBytes)
	{
		ssize_t aRead = aUrl.mHttps
			? SSL_read(aSsl, aBuffer, sizeof(aBuffer))
			: ::recv(aFd, aBuffer, sizeof(aBuffer), 0);
		if (aRead <= 0)
			break;
		aRaw.append(aBuffer, static_cast<size_t>(aRead));
	}

	if (aSsl) { SSL_shutdown(aSsl); SSL_free(aSsl); SSL_CTX_free(aCtx); }
	::close(aFd);

	// ---- 分离响应头与响应体 ----
	size_t aHeaderEnd = aRaw.find("\r\n\r\n");
	if (aHeaderEnd == std::string::npos)
	{
		theError = "响应格式错误（缺少头部结束标记）";
		return false;
	}
	std::string aHeaders = aRaw.substr(0, aHeaderEnd);
	std::string aBody = aRaw.substr(aHeaderEnd + 4);

	// 状态码
	int aStatusCode = 0;
	{
		size_t aSpace = aHeaders.find(' ');
		if (aSpace != std::string::npos)
		{
			try { aStatusCode = std::stoi(aHeaders.substr(aSpace + 1, 3)); }
			catch (...) { aStatusCode = 0; }
		}
	}

	// chunked 传输编码需要解码
	bool aChunked = false;
	{
		std::string aLowerHeaders = aHeaders;
		std::transform(aLowerHeaders.begin(), aLowerHeaders.end(), aLowerHeaders.begin(),
			[](unsigned char c) { return static_cast<char>(std::tolower(c)); });
		aChunked = aLowerHeaders.find("transfer-encoding: chunked") != std::string::npos;
	}
	if (aChunked)
	{
		std::string aDecoded;
		size_t aPos = 0;
		while (aPos < aBody.size())
		{
			size_t aLineEnd = aBody.find("\r\n", aPos);
			if (aLineEnd == std::string::npos)
				break;
			size_t aChunkLen = 0;
			try { aChunkLen = std::stoul(aBody.substr(aPos, aLineEnd - aPos), nullptr, 16); }
			catch (...) { break; }
			if (aChunkLen == 0)
				break;
			aPos = aLineEnd + 2;
			if (aPos + aChunkLen > aBody.size())
				break;
			aDecoded.append(aBody, aPos, aChunkLen);
			aPos += aChunkLen + 2;
		}
		aBody = aDecoded;
	}

	if (aStatusCode < 200 || aStatusCode >= 300)
	{
		theError = std::format("HTTP {}：{}", aStatusCode, aBody.substr(0, 300));
		return false;
	}

	theResponse = aBody;
	return true;
#endif
}
