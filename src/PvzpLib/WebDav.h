/*
 * WebDAV 存档同步。
 *
 * 把 savedir/userdata/ 下的存档与云端目录做双向同步：
 * 本地较新就上传，云端较新就拉取，只在一边存在就传输。
 * 可选是否把 cheats.cfg（作弊器与 AI 配置）也同步。
 */

#ifndef PVZP_PVZPLIB_WEBDAV_H
#define PVZP_PVZPLIB_WEBDAV_H

#include <string>
#include <vector>

// 同步方向：自动按时间戳判断，或强制单向
enum class SyncDirection
{
	Auto,		// 本地新则上传，云端新则下载
	Upload,		// 强制把本地文件全部上传
	Download	// 强制把云端文件全部下载
};

struct WebDavConfig
{
	std::string		mUrl;			// 例如 https://webdav.example.com
	std::string		mUser;
	std::string		mPass;
	std::string		mRemoteDir = "PvZPortable";		// 云端子目录
	bool			mSyncCheats = false;
};

struct WebDavEntry
{
	std::string		mName;			// 文件名（不含路径）
	long long		mModified = 0;	// Unix 时间戳（秒）
	long long		mSize = 0;
	bool			mIsDir = false;
};

struct WebDavSyncResult
{
	int				mUploaded = 0;
	int				mDownloaded = 0;
	int				mSkipped = 0;
	int				mFailed = 0;
	// 每个文件一行说明，展示给用户
	std::vector<std::string>	mLog;
};

class WebDavSync
{
public:
	// 列出云端目录（Depth:1）。目录不存在时先 MKCOL 创建。
	static bool		ListRemote(const WebDavConfig& theConfig,
						const std::string& theSubDir,
						std::vector<WebDavEntry>& theOut,
						std::string& theError);

	// 上传 / 下载单个文件
	static bool		Upload(const WebDavConfig& theConfig, const std::string& theRemotePath,
						const std::string& theData, std::string& theError);
	static bool		Download(const WebDavConfig& theConfig, const std::string& theRemotePath,
						std::string& theData, std::string& theError);

	// 双向同步 theLocalDir 下的文件（只同步普通文件，不含子目录）
	static bool		Sync(const WebDavConfig& theConfig,
						const std::string& theLocalDir,
						const std::vector<std::string>& theExtraFiles,
						WebDavSyncResult& theResult,
						std::string& theError,
						SyncDirection theDirection = SyncDirection::Auto);

	// 从 user1.dat 内容解析存档摘要（关卡、金币、通关次数）
	static std::string	DescribeSaveFile(const std::string& theData);

	// 读取本地 user1.dat 并返回摘要；文件不存在返回空串
	static std::string	DescribeLocalSave(const std::string& theLocalPath);
};

#endif
