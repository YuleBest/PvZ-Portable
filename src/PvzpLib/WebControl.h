/*
 * Web 控制面板：HTTP 服务线程，供浏览器远程开关作弊功能并查看游戏状态。
 *
 * 线程模型：
 *   - HTTP 线程只读取 std::atomic 命令值、只写 std::atomic 请求；
 *   - 主线程每帧在 LawnApp::UpdateFrames() 里调用 PollCommands() 消费请求、
 *     在 Board::Update() 里调用 PublishState() 发布状态快照；
 *   - 绝不跨线程直接读写游戏对象，避免数据竞争。
 */

#ifndef PVZP_PVZPLIB_WEBCONTROL_H
#define PVZP_PVZPLIB_WEBCONTROL_H

#include <atomic>
#include <mutex>
#include <cstdint>
#include <string>
#include <thread>

#include "AiClient.h"
#include "WebDav.h"

class LawnApp;

// 主线程发布的状态快照（网页只读这些原子量）
struct WebGameState
{
	std::atomic<int>		mSunMoney{0};
	std::atomic<int>		mLevel{0};
	std::atomic<int>		mCurrentWave{0};
	std::atomic<int>		mNumWaves{0};
	std::atomic<int>		mZombieCount{0};
	std::atomic<int>		mPlantCount{0};
	std::atomic<int>		mGameMode{0};
	std::atomic<int>		mGameScene{0};
	std::atomic<bool>		mPaused{false};
	std::atomic<bool>		mHasBoard{false};
};

class WebControlServer
{
public:
	WebControlServer() = default;
	~WebControlServer();

	WebControlServer(const WebControlServer&) = delete;
	WebControlServer& operator=(const WebControlServer&) = delete;

	// 启动监听线程。theBindAddress 为 "127.0.0.1" 或 "0.0.0.0"。
	// 失败返回 false，theError 写入原因。
	bool				Start(LawnApp* theApp, const std::string& theBindAddress, int thePort, std::string& theError);

	// 停止并 join 线程。可重复调用。
	void				Stop();

	bool				IsRunning() const { return mRunning.load(); }
	int					GetPort() const { return mPort; }

	// 以下两个由主线程调用
	void				PollCommands();		// 消费网页发来的开关/倍速请求
	void				PublishState();		// 发布游戏状态快照

	// 配置持久化（主线程调用）：开关、倍速与 AI 配置存到 savedir 下的
	// cheats.cfg，避免每次启动重新设置
	void				LoadConfig();
	void				SaveConfig();
	std::string			BuildConfigText();

	// WebDAV：启动同步（工作线程）与等待结束（Stop 时用）
	bool				StartSync(SyncDirection theDirection = SyncDirection::Auto);
	void				SyncWorkerLoop();
	void				StopSync();

private:
	void				ServerLoop();
	void				HandleClient(int theSocketFd);
	std::string			BuildStateJson() const;
	std::string			BuildIndexHtml() const;
	std::string			BuildResponse(int theStatus, const char* theStatusText,
							const std::string& theContentType, const std::string& theBody) const;

	LawnApp*			mApp = nullptr;
	std::thread			mThread;
	std::atomic<bool>	mRunning{false};
	std::atomic<bool>	mStopRequested{false};
	int					mListenFd = -1;
	int					mPort = 0;

	WebGameState		mState;

	// 网页 -> 主线程 的命令请求（主线程消费后清零）
	std::atomic<int>		mPendingSpeed{-1};		// -1 表示无请求
	std::atomic<int>		mPendingAutoSun{-1};		// -1 无请求，0 关，1 开
	std::atomic<int>		mPendingHealthBars{-1};	// -1 无请求，0 关，1 开
	std::atomic<int>		mPendingShieldBars{-1};
	std::atomic<int>		mPendingHeadlessZero{-1};
	std::atomic<int>		mPendingSnapZombiesOnly{-1};
	std::atomic<int>		mPendingPeaAsCob{-1};
	std::atomic<int>		mPendingProjDamage{-1};
	std::atomic<int>		mPendingDamageText{-1};
	std::atomic<int>		mPendingCooldown{-1};
	std::atomic<int>		mPendingInfiniteSun{-1};
	std::atomic<int>		mPendingNoCooldown{-1};
	std::atomic<int>		mPendingFreePlanting{-1};
	std::atomic<int>		mPendingGodMode{-1};
	std::atomic<int>		mPendingPauseSpawn{-1};
	std::atomic<int>		mPendingPlantCountdown{-1};
	std::atomic<int>		mPendingWavePrediction{-1};
	std::atomic<int>		mPendingUnitNames{-1};
	std::atomic<int>		mPendingZombieSpeed{-1};
	std::atomic<int>		mPendingAutoCoins{-1};
	// 一次性动作：-1 无请求，1 触发一次
	std::atomic<int>		mPendingWinLevel{-1};
	std::atomic<int>		mPendingClearZombies{-1};
	std::atomic<int>		mPendingAddCoins{-1};
	std::atomic<int>		mPendingClearGraves{-1};
	std::atomic<int>		mPendingClearFog{-1};
	std::atomic<int>		mPendingSnap{-1};
	std::atomic<int>		mPendingStats{-1};

	// 当前作弊状态（网页读取展示）
	std::atomic<bool>	mAutoCollectSun{false};
	std::atomic<bool>	mShowHealthBars{false};
	std::atomic<bool>	mShowShieldBars{false};
	std::atomic<bool>	mHeadlessZeroHealth{false};
	std::atomic<bool>	mSnapZombiesOnly{false};
	std::atomic<bool>	mPeaAsCob{false};
	std::atomic<int>		mGameSpeed{1};
	std::atomic<bool>	mShowProjectileDamage{false};
	std::atomic<bool>	mShowDamageText{false};
	std::atomic<bool>	mShowCooldown{false};
	std::atomic<bool>	mInfiniteSun{false};
	std::atomic<bool>	mNoCooldown{false};
	std::atomic<bool>	mFreePlanting{false};
	std::atomic<bool>	mGodMode{false};
	std::atomic<bool>	mPauseSpawning{false};
	std::atomic<bool>	mShowPlantCountdown{false};
	std::atomic<bool>	mShowWavePrediction{false};
	std::atomic<bool>	mShowUnitNames{false};
	std::atomic<bool>	mShowZombieSpeed{false};
	std::atomic<bool>	mAutoCollectCoins{false};
	std::atomic<bool>	mShowStats{false};
	std::atomic<bool>	mSunScoreMode{false};		// 当前是否处于把阳光当分数的小游戏
	std::atomic<int>		mPlayerCoins{0};			// 玩家金币总数（网页展示）

	// 本局阵容 JSON：主线程生成，HTTP 线程只读（需要 mutex 保护字符串）
	std::mutex				mLineupMutex;
	std::string				mLineupJson = "{\"available\":false}";
	int						mLineupKey = -1;
	int						mLineupSlots = -1;	// 槽位数变化（关卡介绍里买升级）也要重建
	int						mLineupShopMask = -1;	// 商店购买的植物集变化也要重建

	// AI 推荐：配置存在内存里（不落盘，避免 API key 明文写入 registry.regemu），
	// 请求由 AiClient 的工作线程执行
	AiClient				mAi;

	// WebDAV 同步（独立工作线程，避免阻塞网页服务）
	WebDavConfig			mWebDav;
	std::thread				mSyncThread;
	std::atomic<int>		mSyncDirection{0};	// 0 自动，1 强制上传，2 强制下载
	std::atomic<bool>		mSyncStopRequested{false};
	std::atomic<bool>		mSyncBusy{false};
	std::atomic<int>		mSyncStatus{0};		// 0 idle / 1 running / 2 done / 3 error
	std::mutex				mSyncMutex;
	std::string				mSyncResult;
	std::string				mSyncError;
	std::mutex				mWebDavMutex;		// 保护 mWebDav 配置

	std::string				mConfigPath;
	std::string				mLastSavedConfig;	// 上次写盘的内容，内容没变就不重复写
	std::mutex				mAiConfigMutex;
	std::string				mAiBaseUrl;
	std::string				mAiApiKey;
	std::string				mAiModel;
	std::string				mAiEffort;
};

extern WebControlServer* gWebControl;

#endif
