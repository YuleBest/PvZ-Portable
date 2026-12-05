/*
 * AI 推荐阵容：HTTP/HTTPS 客户端与工作线程。
 *
 * 线程模型：
 *   - 主线程调用 StartRequest() 提交任务（快照字符串 + 配置），立即返回；
 *   - 工作线程做 DNS/TCP/TLS/HTTP POST，不阻塞 HTTP 服务线程也不阻塞主线程；
 *   - 结果写入 mutex 保护的字符串，状态用 std::atomic 发布供网页轮询。
 *
 * TLS 用 OpenSSL 静态链接（Android/iOS 上没有系统 OpenSSL）。
 */

#ifndef PVZP_PVZPLIB_AICLIENT_H
#define PVZP_PVZPLIB_AICLIENT_H

#include <atomic>
#include <mutex>
#include <string>
#include <thread>

// 请求状态
enum class AiStatus : int
{
	IDLE = 0,
	RUNNING = 1,
	DONE = 2,
	ERROR = 3,
};

struct AiConfig
{
	std::string	mBaseUrl;		// 例如 https://api.openai.com/v1
	std::string	mApiKey;
	std::string	mModel;
	std::string	mEffort;		// 思考强度：low / medium / high，空表示不传
};

class AiClient
{
public:
	AiClient() = default;
	~AiClient();

	AiClient(const AiClient&) = delete;
	AiClient& operator=(const AiClient&) = delete;

	// 提交一次推荐请求。theLineupJson 是本局阵容快照。
	// 已有请求在跑时返回 false。
	bool				StartRequest(const AiConfig& theConfig, const std::string& theLineupJson);

	// 阻塞等待当前请求结束（Stop 时用）
	void				WaitIdle();

	// 请求状态与结果（线程安全）
	AiStatus			GetStatus() const { return static_cast<AiStatus>(mStatus.load()); }
	std::string			GetResult();		// JSON：{"plants":[...],"summary":"..."}
	std::string			GetReasoning();		// 模型的思考过程
	std::string			GetError();

	void				Stop();

private:
	void				WorkerLoop();
	// 实际发起 HTTP(S) 请求，返回响应体；失败时 theError 写入原因
	bool				DoHttpPost(const AiConfig& theConfig, const std::string& theBody,
							std::string& theResponse, std::string& theError);
	std::string			BuildRequestBody(const AiConfig& theConfig, const std::string& theLineupJson) const;

	std::thread			mThread;
	std::atomic<bool>	mStopRequested{false};
	std::atomic<int>	mStatus{static_cast<int>(AiStatus::IDLE)};
	std::atomic<bool>	mBusy{false};

	// 任务参数：StartRequest 写入，WorkerLoop 读取
	std::mutex			mTaskMutex;
	AiConfig			mTaskConfig;
	std::string			mTaskLineup;
	bool				mHasTask = false;

	// 结果
	std::mutex			mResultMutex;
	std::string			mResult;
	std::string			mReasoning;
	std::string			mError;
};

#endif
