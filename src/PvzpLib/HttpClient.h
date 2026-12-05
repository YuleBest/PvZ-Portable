/*
 * 通用 HTTP/HTTPS 客户端（POSIX + OpenSSL）。
 *
 * 从 AiClient 里抽出来，供 AI 推荐与 WebDAV 同步共用：
 * 支持任意方法（GET/PUT/POST/PROPFIND/MKCOL/DELETE）、自定义头、请求体，
 * 处理 DNS、TLS 握手与证书校验、chunked 解码、超时与响应大小上限。
 */

#ifndef PVZP_PVZPLIB_HTTPCLIENT_H
#define PVZP_PVZPLIB_HTTPCLIENT_H

#include <string>
#include <string_view>
#include <vector>

struct HttpHeader
{
	std::string		mName;
	std::string		mValue;
};

struct HttpResult
{
	int				mStatus = 0;		// HTTP 状态码
	std::string		mBody;				// 响应体（chunked 已解码）
};

// 发一次 HTTP(S) 请求。成功返回 true（即使状态码非 2xx），失败返回 false 并写 theError。
bool PvzpHttpRequest(
	const std::string& theMethod,
	const std::string& theUrl,
	const std::vector<HttpHeader>& theHeaders,
	const std::string& theBody,
	int theTimeoutSec,
	HttpResult& theResult,
	std::string& theError);

// Base64 编码（WebDAV 的 Basic Auth 需要）
std::string PvzpBase64Encode(std::string_view theInput);

#endif
