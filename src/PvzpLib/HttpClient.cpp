/*
 * 通用 HTTP/HTTPS 客户端实现（POSIX + OpenSSL）。
 */

#include "HttpClient.h"

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <format>
#include <string>
#include <string_view>
#include <system_error>
#include <vector>

#if defined(__EMSCRIPTEN__) || defined(_WIN32)
#define PVZP_HTTP_DISABLED 1
#else
#define PVZP_HTTP_DISABLED 0

#include <arpa/inet.h>
#include <netdb.h>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <unistd.h>

#include <openssl/err.h>
#include <openssl/ssl.h>
#endif

namespace
{
	constexpr size_t	kMaxResponseBytes = 16 * 1024 * 1024;	// 单次响应上限 16MB

#if !PVZP_HTTP_DISABLED
	// 目录模式按 <subject hash>.<n> 找证书，而 Android 的 cacerts 用 BoringSSL
	// 的 hash 命名，OpenSSL 认不出来；目录模式返回 1 也只说明查找路径注册成功，
	// 并不代表真加载到了证书。所以这里一律逐个文件加载，不依赖 hash 索引
	bool LoadCaDirectory(SSL_CTX* theCtx, const char* theDir)
	{
		std::error_code anError;
		int aLoaded = 0;
		for (const auto& anEntry : std::filesystem::directory_iterator(theDir, anError))
		{
			if (!anEntry.is_regular_file())
				continue;
			std::string aPath = anEntry.path().string();
			if (SSL_CTX_load_verify_locations(theCtx, aPath.c_str(), nullptr) == 1)
				aLoaded++;
		}
		return aLoaded > 0;
	}

	// 静态链接的 OpenSSL 的 openssl_dir 指向构建目录，运行时找不到系统 CA，
	// SSL_CTX_set_default_verify_paths() 会失效。这里显式尝试各平台常见路径
	bool LoadSystemCaCerts(SSL_CTX* theCtx)
	{
		if (const char* aFile = std::getenv("SSL_CERT_FILE"))
		{
			if (SSL_CTX_load_verify_locations(theCtx, aFile, nullptr) == 1)
				return true;
		}
		if (const char* aDir = std::getenv("SSL_CERT_DIR"))
		{
			if (LoadCaDirectory(theCtx, aDir))
				return true;
		}

		static constexpr const char* kCaPaths[] = {
			"/etc/ssl/certs/ca-certificates.crt",	// Debian / Ubuntu
			"/etc/pki/tls/certs/ca-bundle.crt",		// RHEL / Fedora / CentOS
			"/etc/ssl/cert.pem",					// Alpine / macOS
			"/etc/ssl/ca-bundle.pem",				// openSUSE
			"/usr/local/etc/openssl@3/cert.pem",	// Homebrew Intel
			"/opt/homebrew/etc/openssl@3/cert.pem",	// Homebrew Apple Silicon
			"/apex/com.android.conscrypt/cacerts",	// Android 14+（目录）
			"/system/etc/security/cacerts",			// Android（目录）
		};
		for (const char* aPath : kCaPaths)
		{
			struct stat aStat{};
			if (stat(aPath, &aStat) != 0)
				continue;
			if (S_ISDIR(aStat.st_mode))
			{
				if (LoadCaDirectory(theCtx, aPath))
					return true;
			}
			else if (SSL_CTX_load_verify_locations(theCtx, aPath, nullptr) == 1)
			{
				return true;
			}
		}

		// 都找不到时退回 OpenSSL 默认路径
		return SSL_CTX_set_default_verify_paths(theCtx) == 1;
	}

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
		theOut.mPath = (aSlash == std::string::npos) ? "/" : aRest.substr(aSlash);

		size_t aColon = aHostPort.rfind(':');
		if (aColon != std::string::npos && aHostPort.find(']') == std::string::npos)
		{
			theOut.mHost = aHostPort.substr(0, aColon);
			try { theOut.mPort = std::stoi(aHostPort.substr(aColon + 1)); }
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
		return true;
	}
#endif
}

std::string PvzpBase64Encode(std::string_view theInput)
{
	static constexpr char kTable[] =
		"ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";

	std::string aOut;
	aOut.reserve((theInput.size() + 2) / 3 * 4);

	size_t i = 0;
	while (i + 2 < theInput.size())
	{
		unsigned int aTriple =
			(static_cast<unsigned char>(theInput[i]) << 16) |
			(static_cast<unsigned char>(theInput[i + 1]) << 8) |
			static_cast<unsigned char>(theInput[i + 2]);
		aOut += kTable[(aTriple >> 18) & 0x3F];
		aOut += kTable[(aTriple >> 12) & 0x3F];
		aOut += kTable[(aTriple >> 6) & 0x3F];
		aOut += kTable[aTriple & 0x3F];
		i += 3;
	}

	size_t aLeft = theInput.size() - i;
	if (aLeft == 1)
	{
		unsigned int aTriple = static_cast<unsigned char>(theInput[i]) << 16;
		aOut += kTable[(aTriple >> 18) & 0x3F];
		aOut += kTable[(aTriple >> 12) & 0x3F];
		aOut += "==";
	}
	else if (aLeft == 2)
	{
		unsigned int aTriple =
			(static_cast<unsigned char>(theInput[i]) << 16) |
			(static_cast<unsigned char>(theInput[i + 1]) << 8);
		aOut += kTable[(aTriple >> 18) & 0x3F];
		aOut += kTable[(aTriple >> 12) & 0x3F];
		aOut += kTable[(aTriple >> 6) & 0x3F];
		aOut += '=';
	}
	return aOut;
}

bool PvzpHttpRequest(
	const std::string& theMethod,
	const std::string& theUrl,
	const std::vector<HttpHeader>& theHeaders,
	const std::string& theBody,
	int theTimeoutSec,
	HttpResult& theResult,
	std::string& theError)
{
#if PVZP_HTTP_DISABLED
	(void)theMethod; (void)theUrl; (void)theHeaders; (void)theBody;
	(void)theTimeoutSec;
	theError = "当前平台不支持 HTTP 请求";
	return false;
#else
	ParsedUrl aUrl;
	if (!ParseUrl(theUrl, aUrl, theError))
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

	timeval aTimeout{};
	aTimeout.tv_sec = theTimeoutSec;
	::setsockopt(aFd, SOL_SOCKET, SO_RCVTIMEO, &aTimeout, sizeof(aTimeout));
	::setsockopt(aFd, SOL_SOCKET, SO_SNDTIMEO, &aTimeout, sizeof(aTimeout));

	// ---- TLS ----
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
		// 必须验证证书链与主机名；CA 用显式路径，静态 OpenSSL 的默认路径不可靠
		LoadSystemCaCerts(aCtx);
		SSL_CTX_set_verify(aCtx, SSL_VERIFY_PEER, nullptr);

		aSsl = SSL_new(aCtx);
		SSL_set_fd(aSsl, aFd);
		SSL_set_tlsext_host_name(aSsl, aUrl.mHost.c_str());
		SSL_set1_host(aSsl, aUrl.mHost.c_str());
		if (SSL_connect(aSsl) != 1)
		{
			char aBuf[256];
			ERR_error_string_n(ERR_get_error(), aBuf, sizeof(aBuf));
			SSL_free(aSsl);
			SSL_CTX_free(aCtx);
			::close(aFd);
			theError = std::string("TLS 握手失败：") + aBuf;
			return false;
		}
	}

	// ---- 构造请求 ----
	std::string aRequest = theMethod + " " + aUrl.mPath + " HTTP/1.1\r\n";
	aRequest += "Host: " + aUrl.mHost;
	if ((aUrl.mHttps && aUrl.mPort != 443) || (!aUrl.mHttps && aUrl.mPort != 80))
		aRequest += ":" + aPortStr;
	aRequest += "\r\n";
	for (const HttpHeader& aHeader : theHeaders)
		aRequest += aHeader.mName + ": " + aHeader.mValue + "\r\n";
	if (!theBody.empty() || theMethod == "PUT" || theMethod == "POST")
		aRequest += "Content-Length: " + std::to_string(theBody.size()) + "\r\n";
	aRequest += "Connection: close\r\n";
	aRequest += "\r\n";
	aRequest += theBody;

	// ---- 发送 ----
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

	// ---- 接收 ----
	std::string aRaw;
	char aBuffer[16384];
	while (aRaw.size() < kMaxResponseBytes)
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

	// ---- 解析响应 ----
	size_t aHeaderEnd = aRaw.find("\r\n\r\n");
	if (aHeaderEnd == std::string::npos)
	{
		theError = "响应格式错误（缺少头部结束标记）";
		return false;
	}
	std::string aHeaders = aRaw.substr(0, aHeaderEnd);
	std::string aBodyOut = aRaw.substr(aHeaderEnd + 4);

	// 状态码
	{
		size_t aSpace = aHeaders.find(' ');
		if (aSpace != std::string::npos)
		{
			try { theResult.mStatus = std::stoi(aHeaders.substr(aSpace + 1, 3)); }
			catch (...) { theResult.mStatus = 0; }
		}
	}

	// chunked 解码（207 Multi-Status 与 GET 都可能用到）
	bool aChunked = false;
	{
		std::string aLower = aHeaders;
		std::transform(aLower.begin(), aLower.end(), aLower.begin(),
			[](unsigned char c) { return static_cast<char>(std::tolower(c)); });
		aChunked = aLower.find("transfer-encoding: chunked") != std::string::npos;
	}
	if (aChunked)
	{
		std::string aDecoded;
		size_t aPos = 0;
		while (aPos < aBodyOut.size())
		{
			size_t aLineEnd = aBodyOut.find("\r\n", aPos);
			if (aLineEnd == std::string::npos)
				break;
			size_t aChunkLen = 0;
			try { aChunkLen = std::stoul(aBodyOut.substr(aPos, aLineEnd - aPos), nullptr, 16); }
			catch (...) { break; }
			if (aChunkLen == 0)
				break;
			aPos = aLineEnd + 2;
			if (aPos + aChunkLen > aBodyOut.size())
				break;
			aDecoded.append(aBodyOut, aPos, aChunkLen);
			aPos += aChunkLen + 2;
		}
		aBodyOut = aDecoded;
	}

	theResult.mBody = std::move(aBodyOut);
	return true;
#endif
}
