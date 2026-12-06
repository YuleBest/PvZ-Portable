/*
 * WebDAV 存档同步实现。
 */

#include "WebDav.h"

#include "HttpClient.h"
#include "../SexyAppFramework/FileSystem.h"

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <ctime>
#include <filesystem>
#include <format>
#include <map>
#include <string>
#include <sys/stat.h>

// utime 是 POSIX 专有的，Windows 用 _utime + <sys/utime.h>
#if defined(_WIN32)
#include <sys/utime.h>
#define PVZP_UTIME _utime
using PvzpUtimeBuf = struct _utimbuf;
#else
#include <utime.h>
#define PVZP_UTIME utime
using PvzpUtimeBuf = struct utimbuf;
#endif

namespace
{
	// 公历日期转「距 1970-01-01 的天数」（Howard Hinnant 的 days_from_civil）
	long long DaysFromCivil(int theYear, unsigned theMonth, unsigned theDay)
	{
		int aYear = theYear - (theMonth <= 2 ? 1 : 0);
		const int anEra = (aYear >= 0 ? aYear : aYear - 399) / 400;
		const unsigned aYoe = static_cast<unsigned>(aYear - anEra * 400);
		const unsigned aDoy = (153u * (theMonth + (theMonth > 2 ? -3 : 9)) + 2u) / 5u + theDay - 1u;
		const unsigned aDoe = aYoe * 365u + aYoe / 4u - aYoe / 100u + aDoy;
		return static_cast<long long>(anEra) * 146097LL + static_cast<long long>(aDoe) - 719468LL;
	}

	// RFC 1123 时间（PROPFIND 返回的 getlastmodified）转 Unix 秒。
	// strptime / timegm 是 POSIX 专有（MinGW 没有），这里手写解析
	long long ParseHttpDate(const std::string& theText)
	{
		// 形如 "Sat, 05 Dec 2026 19:29:50 GMT"
		size_t aComma = theText.find(',');
		if (aComma == std::string::npos)
			return 0;

		int aDay = 0, aYear = 0, anHour = 0, aMinute = 0, aSecond = 0;
		char aMonth[8] = {};
		if (std::sscanf(theText.c_str() + aComma + 1, " %d %3s %d %d:%d:%d",
				&aDay, aMonth, &aYear, &anHour, &aMinute, &aSecond) != 6)
			return 0;

		static constexpr const char* kMonths[] = {
			"Jan", "Feb", "Mar", "Apr", "May", "Jun",
			"Jul", "Aug", "Sep", "Oct", "Nov", "Dec"
		};
		unsigned aMonthNo = 0;
		for (unsigned i = 0; i < 12; i++)
		{
			if (std::strcmp(aMonth, kMonths[i]) == 0)
			{
				aMonthNo = i + 1;
				break;
			}
		}
		if (aMonthNo == 0 || aDay < 1 || aDay > 31)
			return 0;

		long long aDays = DaysFromCivil(aYear, aMonthNo, static_cast<unsigned>(aDay));
		return aDays * 86400LL + anHour * 3600LL + aMinute * 60LL + aSecond;
	}

	// 从 XML 片段里取标签内容（只处理本项目需要的简单情况）
	std::string ExtractTag(const std::string& theXml, const char* theTag)
	{
		std::string aOpen = std::string("<") + theTag + ">";
		std::string aClose = std::string("</") + theTag + ">";
		size_t aStart = theXml.find(aOpen);
		if (aStart == std::string::npos)
			return {};
		aStart += aOpen.size();
		size_t anEnd = theXml.find(aClose, aStart);
		if (anEnd == std::string::npos)
			return {};
		return theXml.substr(aStart, anEnd - aStart);
	}

	// 取 href 的最后一段作为文件名；目录以 / 结尾，去掉
	std::string HrefToName(const std::string& theHref)
	{
		std::string aHref = theHref;
		while (!aHref.empty() && aHref.back() == '/')
			aHref.pop_back();
		size_t aSlash = aHref.rfind('/');
		if (aSlash == std::string::npos)
			return aHref;
		return aHref.substr(aSlash + 1);
	}

	// 简单 URL 解码（处理 %20 这类），够用
	std::string UrlDecode(const std::string& theText)
	{
		std::string aOut;
		aOut.reserve(theText.size());
		for (size_t i = 0; i < theText.size(); i++)
		{
			if (theText[i] == '%' && i + 2 < theText.size())
			{
				auto Hex = [](char c) -> int
				{
					if (c >= '0' && c <= '9') return c - '0';
					if (c >= 'a' && c <= 'f') return c - 'a' + 10;
					if (c >= 'A' && c <= 'F') return c - 'A' + 10;
					return -1;
				};
				int aHigh = Hex(theText[i + 1]);
				int aLow = Hex(theText[i + 2]);
				if (aHigh >= 0 && aLow >= 0)
				{
					aOut += static_cast<char>((aHigh << 4) | aLow);
					i += 2;
					continue;
				}
			}
			aOut += theText[i];
		}
		return aOut;
	}

	std::string JoinUrl(const std::string& theBase, const std::string& theSubDir,
		const std::string& theFile)
	{
		std::string aOut = theBase;
		while (!aOut.empty() && aOut.back() == '/')
			aOut.pop_back();
		aOut += "/" + theSubDir + "/" + theFile;
		return aOut;
	}

	std::vector<HttpHeader> MakeAuthHeaders(const WebDavConfig& theConfig)
	{
		std::vector<HttpHeader> aHeaders;
		std::string aToken = PvzpBase64Encode(theConfig.mUser + ":" + theConfig.mPass);
		aHeaders.push_back({"Authorization", "Basic " + aToken});
		return aHeaders;
	}

	// 把本地文件 mtime 设为指定时间。上传后云端时间是上传时刻，下载后
	// 本地是写入时刻，不同步 mtime 的话下次比较会误判方向、来回传输
	// 存档文件名都是 ASCII（user1.dat / cheats.cfg 等），窄字符串在 Windows 上也安全
	bool SetLocalMTime(const std::string& thePath, long long theTime)
	{
		PvzpUtimeBuf aTimes{};
		aTimes.actime = static_cast<time_t>(theTime);
		aTimes.modtime = static_cast<time_t>(theTime);
		return PVZP_UTIME(thePath.c_str(), &aTimes) == 0;
	}

	long long LocalMTime(const std::string& thePath)
	{
		struct stat aStat{};
		if (stat(thePath.c_str(), &aStat) != 0)
			return 0;
		return static_cast<long long>(aStat.st_mtime);
	}

	bool ReadLocalFile(const std::string& thePath, std::string& theOut)
	{
		FILE* aFile = Sexy::OpenDiskFile(Sexy::PathFromU8(thePath), "rb");
		if (!aFile)
			return false;
		char aBuffer[16384];
		while (true)
		{
			size_t aRead = std::fread(aBuffer, 1, sizeof(aBuffer), aFile);
			if (aRead > 0)
				theOut.append(aBuffer, aRead);
			if (aRead < sizeof(aBuffer))
				break;
		}
		std::fclose(aFile);
		return true;
	}

	bool WriteLocalFile(const std::string& thePath, const std::string& theData)
	{
		return Sexy::WriteDiskFile(Sexy::PathFromU8(thePath), theData.data(), theData.size());
	}

	// 同步一个文件：本地新则上传，云端新则拉取
	enum class SyncAction { Upload, Download, Skip };

	SyncAction DecideSync(const WebDavEntry* theLocal, const WebDavEntry* theRemote,
		SyncDirection theDirection)
	{
		// 强制方向：不管时间戳，本地有就上传 / 云端有就下载
		if (theDirection == SyncDirection::Upload)
			return theLocal ? SyncAction::Upload : SyncAction::Skip;
		if (theDirection == SyncDirection::Download)
			return theRemote ? SyncAction::Download : SyncAction::Skip;

		if (theLocal && !theRemote)
			return SyncAction::Upload;
		if (!theLocal && theRemote)
			return SyncAction::Download;
		if (!theLocal && !theRemote)
			return SyncAction::Skip;

		// HTTP 时间是秒级，给 2 秒容差
		constexpr long long kTolerance = 2;
		if (theLocal->mModified > theRemote->mModified + kTolerance)
			return SyncAction::Upload;
		if (theRemote->mModified > theLocal->mModified + kTolerance)
			return SyncAction::Download;
		return SyncAction::Skip;
	}

	// 本地文件列表（只列一层，跳过子目录）
	std::map<std::string, WebDavEntry> ListLocal(const std::string& theDir,
		const std::vector<std::string>& theExtraFiles)
	{
		std::map<std::string, WebDavEntry> aOut;

		// 用 std::filesystem（跨平台，避免手写 readdir）
		std::error_code anEc;
		for (const auto& anEntry : std::filesystem::directory_iterator(
				Sexy::PathFromU8(theDir), anEc))
		{
			if (anEc)
				break;
			if (!anEntry.is_regular_file())
				continue;
			std::string aPath = Sexy::PathToU8(anEntry.path());
			std::string aName = Sexy::PathToU8(anEntry.path().filename());
			WebDavEntry aInfo;
			aInfo.mName = aName;
			aInfo.mModified = LocalMTime(aPath);
			{
			std::error_code aSizeEc;
			auto aSize = anEntry.file_size(aSizeEc);
			aInfo.mSize = aSizeEc ? 0 : static_cast<long long>(aSize);
		}
			aOut[aName] = aInfo;
		}
		// 额外文件（cheats.cfg 在 savedir 根目录而不是 userdata 下）
		for (const std::string& aPath : theExtraFiles)
		{
			std::string aName = Sexy::PathToU8(std::filesystem::path(Sexy::PathFromU8(aPath)).filename());
			WebDavEntry aInfo;
			aInfo.mName = aName;
			aInfo.mModified = LocalMTime(aPath);
			std::error_code aSizeEc;
			auto aSize = std::filesystem::file_size(Sexy::PathFromU8(aPath), aSizeEc);
			aInfo.mSize = aSizeEc ? 0 : static_cast<long long>(aSize);
			aOut[aName] = aInfo;
		}
		return aOut;
	}
}

bool WebDavSync::ListRemote(const WebDavConfig& theConfig, const std::string& theSubDir,
	std::vector<WebDavEntry>& theOut, std::string& theError)
{
	theOut.clear();

	std::string aDirUrl = theConfig.mUrl;
	while (!aDirUrl.empty() && aDirUrl.back() == '/')
		aDirUrl.pop_back();
	aDirUrl += "/" + theSubDir + "/";

	std::vector<HttpHeader> aHeaders = MakeAuthHeaders(theConfig);
	aHeaders.push_back({"Depth", "1"});
	aHeaders.push_back({"Content-Type", "application/xml; charset=utf-8"});

	// 只请求需要的属性，减少响应体积
	std::string aBody =
		"<?xml version=\"1.0\" encoding=\"utf-8\"?>"
		"<propfind xmlns=\"DAV:\"><prop>"
		"<getlastmodified/><getcontentlength/><resourcetype/>"
		"</prop></propfind>";

	HttpResult aResult;
	if (!PvzpHttpRequest("PROPFIND", aDirUrl, aHeaders, aBody, 30, aResult, theError))
		return false;

	if (aResult.mStatus == 404)
	{
		// 目录不存在，创建
		std::vector<HttpHeader> aMkHeaders = MakeAuthHeaders(theConfig);
		HttpResult aMkResult;
		std::string aMkError;
		if (!PvzpHttpRequest("MKCOL", aDirUrl, aMkHeaders, "", 30, aMkResult, aMkError))
		{
			theError = "创建云端目录失败：" + aMkError;
			return false;
		}
		// 201 = 创建成功；405 = 已存在（并发创建），都继续
		if (aMkResult.mStatus != 201 && aMkResult.mStatus != 405 && aMkResult.mStatus != 200)
		{
			theError = std::format("创建云端目录失败：HTTP {}", aMkResult.mStatus);
			return false;
		}
		return true;	// 新建的空目录
	}

	if (aResult.mStatus != 207 && aResult.mStatus != 200)
	{
		theError = std::format("PROPFIND 失败：HTTP {} {}", aResult.mStatus,
			aResult.mBody.substr(0, 200));
		return false;
	}

	// 按 <response> 分段解析
	size_t aPos = 0;
	while (true)
	{
		size_t aStart = aResult.mBody.find("<response", aPos);
		if (aStart == std::string::npos)
			break;
		size_t anEnd = aResult.mBody.find("</response>", aStart);
		if (anEnd == std::string::npos)
			break;
		std::string aChunk = aResult.mBody.substr(aStart, anEnd - aStart);
		aPos = anEnd + 1;

		std::string aHref = ExtractTag(aChunk, "href");
		if (aHref.empty())
			continue;

		WebDavEntry aEntry;
		aEntry.mName = UrlDecode(HrefToName(aHref));
		aEntry.mIsDir = aChunk.find("<collection") != std::string::npos;

		std::string aModified = ExtractTag(aChunk, "getlastmodified");
		if (!aModified.empty())
			aEntry.mModified = ParseHttpDate(aModified);

		std::string aSize = ExtractTag(aChunk, "getcontentlength");
		if (!aSize.empty())
		{
			try { aEntry.mSize = std::stoll(aSize); }
			catch (...) { aEntry.mSize = 0; }
		}

		if (aEntry.mName.empty())
			continue;	// 目录自身（href 是 "/dir/"）
		if (aEntry.mIsDir)
			continue;	// 只同步文件

		theOut.push_back(aEntry);
	}
	return true;
}

bool WebDavSync::Upload(const WebDavConfig& theConfig, const std::string& theRemotePath,
	const std::string& theData, std::string& theError)
{
	std::vector<HttpHeader> aHeaders = MakeAuthHeaders(theConfig);
	aHeaders.push_back({"Content-Type", "application/octet-stream"});

	HttpResult aResult;
	if (!PvzpHttpRequest("PUT", theRemotePath, aHeaders, theData, 60, aResult, theError))
		return false;
	if (aResult.mStatus < 200 || aResult.mStatus >= 300)
	{
		theError = std::format("上传失败：HTTP {}", aResult.mStatus);
		return false;
	}
	return true;
}

bool WebDavSync::Download(const WebDavConfig& theConfig, const std::string& theRemotePath,
	std::string& theData, std::string& theError)
{
	std::vector<HttpHeader> aHeaders = MakeAuthHeaders(theConfig);

	HttpResult aResult;
	if (!PvzpHttpRequest("GET", theRemotePath, aHeaders, "", 60, aResult, theError))
		return false;
	if (aResult.mStatus < 200 || aResult.mStatus >= 300)
	{
		theError = std::format("下载失败：HTTP {}", aResult.mStatus);
		return false;
	}
	theData = std::move(aResult.mBody);
	return true;
}

bool WebDavSync::Sync(const WebDavConfig& theConfig, const std::string& theLocalDir,
	const std::vector<std::string>& theExtraFiles, WebDavSyncResult& theResult,
	std::string& theError, SyncDirection theDirection)
{
	std::vector<WebDavEntry> aRemote;
	if (!ListRemote(theConfig, theConfig.mRemoteDir, aRemote, theError))
		return false;

	std::map<std::string, WebDavEntry> aRemoteMap;
	for (const WebDavEntry& anEntry : aRemote)
		aRemoteMap[anEntry.mName] = anEntry;

	std::map<std::string, WebDavEntry> aLocalMap = ListLocal(theLocalDir, theExtraFiles);

	// 保证本地目录存在
	std::error_code anEc;
	std::filesystem::create_directories(Sexy::PathFromU8(theLocalDir), anEc);

	// 合并所有文件名
	std::vector<std::string> aNames;
	for (const auto& aPair : aLocalMap)
		aNames.push_back(aPair.first);
	for (const auto& aPair : aRemoteMap)
	{
		if (aLocalMap.find(aPair.first) == aLocalMap.end())
			aNames.push_back(aPair.first);
	}
	std::sort(aNames.begin(), aNames.end());

	for (const std::string& aName : aNames)
	{
		auto aLocalItr = aLocalMap.find(aName);
		auto aRemoteItr = aRemoteMap.find(aName);
		const WebDavEntry* aLocal = (aLocalItr == aLocalMap.end()) ? nullptr : &aLocalItr->second;
		const WebDavEntry* aRemotePtr = (aRemoteItr == aRemoteMap.end()) ? nullptr : &aRemoteItr->second;

		SyncAction anAction = DecideSync(aLocal, aRemotePtr, theDirection);
		std::string anActionText;

		if (anAction == SyncAction::Upload)
		{
			// cheats.cfg 在 savedir 根目录，其余在 userdata 下
			std::string aLocalPath = theLocalDir + "/" + aName;
			if (!std::filesystem::exists(Sexy::PathFromU8(aLocalPath)))
			{
				// 尝试 extra files 里的同名路径
				for (const std::string& aPath : theExtraFiles)
				{
					if (Sexy::PathToU8(std::filesystem::path(Sexy::PathFromU8(aPath)).filename()) == aName)
					{
						aLocalPath = aPath;
						break;
					}
				}
			}

			std::string aData;
			if (!ReadLocalFile(aLocalPath, aData))
			{
				theResult.mLog.push_back(aName + " 读取失败");
				theResult.mFailed++;
				continue;
			}
			std::string anError;
			if (Upload(theConfig, JoinUrl(theConfig.mUrl, theConfig.mRemoteDir, aName), aData, anError))
			{
				// 云端时间变成上传时刻，本地也跟到当前时间，避免下次误判
				SetLocalMTime(aLocalPath, static_cast<long long>(time(nullptr)));
				theResult.mLog.push_back(aName + (theDirection == SyncDirection::Upload
					? " 已上传" : " 已上传（本地较新）"));
				theResult.mUploaded++;
			}
			else
			{
				theResult.mLog.push_back(aName + " 上传失败：" + anError);
				theResult.mFailed++;
			}
		}
		else if (anAction == SyncAction::Download)
		{
			std::string aData;
			std::string anError;
			if (!Download(theConfig, JoinUrl(theConfig.mUrl, theConfig.mRemoteDir, aName), aData, anError))
			{
				theResult.mLog.push_back(aName + " 下载失败：" + anError);
				theResult.mFailed++;
				continue;
			}

			// 目标路径：cheats.cfg 在 savedir 根目录，其余在 userdata 下
			std::string aTargetPath = theLocalDir + "/" + aName;
			for (const std::string& aPath : theExtraFiles)
			{
				if (Sexy::PathToU8(std::filesystem::path(Sexy::PathFromU8(aPath)).filename()) == aName)
				{
					aTargetPath = aPath;
					break;
				}
			}

			if (WriteLocalFile(aTargetPath, aData))
			{
				// 本地 mtime 对齐云端时间，否则下次会误判为本地较新而回传
				if (aRemotePtr && aRemotePtr->mModified > 0)
					SetLocalMTime(aTargetPath, aRemotePtr->mModified);
				theResult.mLog.push_back(aName + (theDirection == SyncDirection::Download
					? " 已下载" : " 已下载（云端较新）"));
				theResult.mDownloaded++;
			}
			else
			{
				theResult.mLog.push_back(aName + " 写入本地失败");
				theResult.mFailed++;
			}
		}
		else
		{
			theResult.mLog.push_back(aName + (theDirection == SyncDirection::Auto
				? " 无变化，跳过"
				: (theDirection == SyncDirection::Upload ? " 本地不存在，跳过" : " 云端不存在，跳过")));
			theResult.mSkipped++;
		}
	}

	return true;
}

std::string WebDavSync::DescribeLocalSave(const std::string& theLocalPath)
{
	std::string aData;
	if (!ReadLocalFile(theLocalPath, aData))
		return {};
	return DescribeSaveFile(aData);
}

std::string WebDavSync::DescribeSaveFile(const std::string& theData)
{
	// user1.dat：版本、关卡、金币、通关次数，均为小端 uint32
	if (theData.size() < 16)
		return "存档格式不识别";

	auto ReadU32 = [&theData](size_t theOffset) -> unsigned int
	{
		return static_cast<unsigned int>(static_cast<unsigned char>(theData[theOffset])) |
			(static_cast<unsigned int>(static_cast<unsigned char>(theData[theOffset + 1])) << 8) |
			(static_cast<unsigned int>(static_cast<unsigned char>(theData[theOffset + 2])) << 16) |
			(static_cast<unsigned int>(static_cast<unsigned char>(theData[theOffset + 3])) << 24);
	};

	unsigned int aVersion = ReadU32(0);
	unsigned int aLevel = ReadU32(4);
	unsigned int aCoins = ReadU32(8);
	unsigned int aFinished = ReadU32(12);

	if (aVersion == 0 || aVersion > 100)
		return "存档格式不识别";

	// mCoins 的单位是「十分之一美元」，界面显示时会乘 10（见 LawnApp::GetMoneyString）
	return std::format("关卡 {} · 金额 ${} · 通关 {} 次", aLevel, aCoins * 10, aFinished);
}
