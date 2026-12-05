/*
 * AI 推荐阵容实现：HTTP/HTTPS 客户端、JSON 解析、工作线程。
 *
 * 平台：POSIX（Linux / macOS / Android / iOS）。Windows 与 Emscripten 下
 * StartRequest 直接返回失败，与 WebControl 的平台限制一致。
 */

#include "AiClient.h"
#include "HttpClient.h"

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

	// 取阵容 JSON 顶层的整数字段（目前只有 slots）
	int ExtractIntField(const std::string& theJson, const char* theName)
	{
		JsonValue aRoot;
		JsonParser aParser(theJson);
		if (!aParser.Parse(aRoot))
			return 0;

		const JsonValue* aValue = aRoot.Find(theName);
		if (!aValue || aValue->mType != JsonValue::Type::Number)
			return 0;
		return static_cast<int>(aValue->mNumber);
	}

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

	int aSlots = ExtractIntField(theLineupJson, "slots");
	std::string aUser = "本局数据（JSON）：\n" + theLineupJson;
	if (aSlots > 0)
		aUser += std::format("\n\n请根据以上数据，推荐 {} 株植物。", aSlots);
	else
		aUser += "\n\n请根据以上数据，推荐植物阵容。";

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
	// 交给通用 HTTP 客户端；这里只负责拼 OpenAI 风格的头
	std::vector<HttpHeader> aHeaders;
	aHeaders.push_back({"Authorization", "Bearer " + theConfig.mApiKey});
	aHeaders.push_back({"Content-Type", "application/json"});
	aHeaders.push_back({"Accept", "application/json"});

	std::string aUrl = theConfig.mBaseUrl;
	while (!aUrl.empty() && aUrl.back() == '/')
		aUrl.pop_back();
	aUrl += "/chat/completions";

	HttpResult aResult;
	if (!PvzpHttpRequest("POST", aUrl, aHeaders, theBody, 90, aResult, theError))
		return false;

	if (aResult.mStatus < 200 || aResult.mStatus >= 300)
	{
		theError = std::format("HTTP {}：{}", aResult.mStatus,
			aResult.mBody.substr(0, 300));
		return false;
	}

	theResponse = std::move(aResult.mBody);
	return true;
}
