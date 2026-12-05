/*
 * Web 控制面板：HTTP 服务线程实现。
 *
 * 仅使用 POSIX socket（Linux / macOS / BSD）。Windows 与 Emscripten 下
 * Start() 直接返回 false，不影响其他平台构建。
 */

#include "WebControl.h"

#include "../LawnApp.h"
#include "../Lawn/Board.h"

#include <cerrno>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

#if defined(__EMSCRIPTEN__) || defined(_WIN32)
#define PVZP_WEBCONTROL_DISABLED 1
#else
#define PVZP_WEBCONTROL_DISABLED 0
#include <arpa/inet.h>
#include <netinet/in.h>
#include <poll.h>
#include <sys/socket.h>
#include <unistd.h>
#endif

WebControlServer* gWebControl = nullptr;

namespace
{
	constexpr int		kMaxRequestBytes = 8192;
	constexpr int		kPollTimeoutMs = 200;

	// 从查询串里取整型参数值，例如 "?speed=8&auto=1"
	bool FindIntParam(const std::string& theQuery, const char* theName, int& theOut)
	{
		std::string aKey = std::string(theName) + "=";
		size_t aPos = theQuery.find(aKey);
		if (aPos == std::string::npos)
			return false;

		aPos += aKey.size();
		int aValue = 0;
		bool aAny = false;
		while (aPos < theQuery.size() && theQuery[aPos] >= '0' && theQuery[aPos] <= '9')
		{
			aValue = aValue * 10 + (theQuery[aPos] - '0');
			aAny = true;
			aPos++;
		}
		if (!aAny)
			return false;

		theOut = aValue;
		return true;
	}
}

WebControlServer::~WebControlServer()
{
	Stop();
}

bool WebControlServer::Start(LawnApp* theApp, const std::string& theBindAddress, int thePort, std::string& theError)
{
#if PVZP_WEBCONTROL_DISABLED
	(void)theApp;
	(void)theBindAddress;
	(void)thePort;
	theError = "web control is not supported on this platform";
	return false;
#else
	if (mRunning.load())
	{
		theError = "already running";
		return false;
	}

	mApp = theApp;
	mPort = thePort;

	mListenFd = ::socket(AF_INET, SOCK_STREAM, 0);
	if (mListenFd < 0)
	{
		theError = std::string("socket() failed: ") + std::strerror(errno);
		return false;
	}

	int aReuse = 1;
	::setsockopt(mListenFd, SOL_SOCKET, SO_REUSEADDR, &aReuse, sizeof(aReuse));

	sockaddr_in aAddr{};
	aAddr.sin_family = AF_INET;
	aAddr.sin_port = htons(static_cast<uint16_t>(thePort));
	if (::inet_pton(AF_INET, theBindAddress.c_str(), &aAddr.sin_addr) != 1)
	{
		theError = "invalid bind address: " + theBindAddress;
		::close(mListenFd);
		mListenFd = -1;
		return false;
	}

	if (::bind(mListenFd, reinterpret_cast<sockaddr*>(&aAddr), sizeof(aAddr)) < 0)
	{
		theError = std::string("bind() failed on port ") + std::to_string(thePort) + ": " + std::strerror(errno);
		::close(mListenFd);
		mListenFd = -1;
		return false;
	}

	if (::listen(mListenFd, 8) < 0)
	{
		theError = std::string("listen() failed: ") + std::strerror(errno);
		::close(mListenFd);
		mListenFd = -1;
		return false;
	}

	mStopRequested.store(false);
	mRunning.store(true);
	mThread = std::thread(&WebControlServer::ServerLoop, this);
	return true;
#endif
}

void WebControlServer::Stop()
{
#if !PVZP_WEBCONTROL_DISABLED
	if (!mRunning.load() && mListenFd < 0)
		return;

	mStopRequested.store(true);
	mRunning.store(false);

	if (mThread.joinable())
		mThread.join();

	if (mListenFd >= 0)
	{
		::close(mListenFd);
		mListenFd = -1;
	}
#endif
}

void WebControlServer::ServerLoop()
{
#if !PVZP_WEBCONTROL_DISABLED
	while (!mStopRequested.load())
	{
		pollfd aPfd{};
		aPfd.fd = mListenFd;
		aPfd.events = POLLIN;

		int aReady = ::poll(&aPfd, 1, kPollTimeoutMs);
		if (aReady < 0)
		{
			if (errno == EINTR)
				continue;
			break;
		}
		if (aReady == 0)
			continue;

		sockaddr_in aClientAddr{};
		socklen_t aClientLen = sizeof(aClientAddr);
		int aClientFd = ::accept(mListenFd, reinterpret_cast<sockaddr*>(&aClientAddr), &aClientLen);
		if (aClientFd < 0)
			continue;

		HandleClient(aClientFd);
		::close(aClientFd);
	}
#endif
}

void WebControlServer::HandleClient(int theSocketFd)
{
#if !PVZP_WEBCONTROL_DISABLED
	// 接收超时：防止客户端连上却不发数据，导致 Stop() 的 join() 卡死
	timeval aTimeout{};
	aTimeout.tv_sec = 2;
	aTimeout.tv_usec = 0;
	::setsockopt(theSocketFd, SOL_SOCKET, SO_RCVTIMEO, &aTimeout, sizeof(aTimeout));
	::setsockopt(theSocketFd, SOL_SOCKET, SO_SNDTIMEO, &aTimeout, sizeof(aTimeout));

	std::string aRequest;
	char aBuffer[2048];
	while (aRequest.size() < kMaxRequestBytes)
	{
		ssize_t aRead = ::recv(theSocketFd, aBuffer, sizeof(aBuffer), 0);
		if (aRead <= 0)
			break;
		aRequest.append(aBuffer, static_cast<size_t>(aRead));
		if (aRequest.find("\r\n\r\n") != std::string::npos)
			break;
	}

	if (aRequest.empty())
		return;

	// 解析 "GET /path?query HTTP/1.1"
	size_t aSpace = aRequest.find(' ');
	if (aSpace == std::string::npos)
		return;
	size_t aSecondSpace = aRequest.find(' ', aSpace + 1);
	if (aSecondSpace == std::string::npos)
		return;

	std::string aTarget = aRequest.substr(aSpace + 1, aSecondSpace - aSpace - 1);
	std::string aPath = aTarget;
	std::string aQuery;
	size_t aQuestion = aTarget.find('?');
	if (aQuestion != std::string::npos)
	{
		aPath = aTarget.substr(0, aQuestion);
		aQuery = aTarget.substr(aQuestion + 1);
	}

	std::string aResponse;

	if (aPath == "/" || aPath == "/index.html")
	{
		aResponse = BuildResponse(200, "OK", "text/html; charset=utf-8", BuildIndexHtml());
	}
	else if (aPath == "/api/state")
	{
		aResponse = BuildResponse(200, "OK", "application/json; charset=utf-8", BuildStateJson());
	}
	else if (aPath == "/api/set")
	{
		int aValue = 0;
		if (FindIntParam(aQuery, "speed", aValue))
			mPendingSpeed.store(aValue < 1 ? 1 : (aValue > 32 ? 32 : aValue));
		if (FindIntParam(aQuery, "auto", aValue))
			mPendingAutoSun.store(aValue ? 1 : 0);
		if (FindIntParam(aQuery, "bars", aValue))
			mPendingHealthBars.store(aValue ? 1 : 0);
		if (FindIntParam(aQuery, "proj", aValue))
			mPendingProjDamage.store(aValue ? 1 : 0);
		if (FindIntParam(aQuery, "dmgtext", aValue))
			mPendingDamageText.store(aValue ? 1 : 0);
		if (FindIntParam(aQuery, "cooldown", aValue))
			mPendingCooldown.store(aValue ? 1 : 0);
		if (FindIntParam(aQuery, "infsun", aValue))
			mPendingInfiniteSun.store(aValue ? 1 : 0);
		if (FindIntParam(aQuery, "nocd", aValue))
			mPendingNoCooldown.store(aValue ? 1 : 0);
		if (FindIntParam(aQuery, "freeplant", aValue))
			mPendingFreePlanting.store(aValue ? 1 : 0);
		if (FindIntParam(aQuery, "god", aValue))
			mPendingGodMode.store(aValue ? 1 : 0);
		if (FindIntParam(aQuery, "pausespawn", aValue))
			mPendingPauseSpawn.store(aValue ? 1 : 0);
		if (FindIntParam(aQuery, "plantcd", aValue))
			mPendingPlantCountdown.store(aValue ? 1 : 0);
		if (FindIntParam(aQuery, "wavepred", aValue))
			mPendingWavePrediction.store(aValue ? 1 : 0);
		// 一次性动作：只要带参数就触发
		if (FindIntParam(aQuery, "win", aValue) && aValue)
			mPendingWinLevel.store(1);
		if (FindIntParam(aQuery, "clear", aValue) && aValue)
			mPendingClearZombies.store(1);

		aResponse = BuildResponse(200, "OK", "application/json; charset=utf-8", "{\"ok\":true}");
	}
	else
	{
		aResponse = BuildResponse(404, "Not Found", "text/plain; charset=utf-8", "not found");
	}

	// MSG_NOSIGNAL 是 Linux 专有；其他 POSIX 平台靠 SO_NOSIGPIPE 或忽略 SIGPIPE
#ifdef MSG_NOSIGNAL
	::send(theSocketFd, aResponse.data(), aResponse.size(), MSG_NOSIGNAL);
#else
	::send(theSocketFd, aResponse.data(), aResponse.size(), 0);
#endif
#else
	(void)theSocketFd;
#endif
}

std::string WebControlServer::BuildStateJson() const
{
	std::string aJson = "{";
	aJson += "\"sun\":" + std::to_string(mState.mSunMoney.load());
	aJson += ",\"level\":" + std::to_string(mState.mLevel.load());
	aJson += ",\"wave\":" + std::to_string(mState.mCurrentWave.load());
	aJson += ",\"waves\":" + std::to_string(mState.mNumWaves.load());
	aJson += ",\"zombies\":" + std::to_string(mState.mZombieCount.load());
	aJson += ",\"plants\":" + std::to_string(mState.mPlantCount.load());
	aJson += ",\"mode\":" + std::to_string(mState.mGameMode.load());
	aJson += ",\"scene\":" + std::to_string(mState.mGameScene.load());
	aJson += ",\"paused\":" + std::string(mState.mPaused.load() ? "true" : "false");
	aJson += ",\"hasBoard\":" + std::string(mState.mHasBoard.load() ? "true" : "false");
	aJson += ",\"autoSun\":" + std::string(mAutoCollectSun.load() ? "true" : "false");
	aJson += ",\"healthBars\":" + std::string(mShowHealthBars.load() ? "true" : "false");
	aJson += ",\"speed\":" + std::to_string(mGameSpeed.load());
	aJson += ",\"projDamage\":" + std::string(mShowProjectileDamage.load() ? "true" : "false");
	aJson += ",\"damageText\":" + std::string(mShowDamageText.load() ? "true" : "false");
	aJson += ",\"cooldown\":" + std::string(mShowCooldown.load() ? "true" : "false");
	aJson += ",\"infiniteSun\":" + std::string(mInfiniteSun.load() ? "true" : "false");
	aJson += ",\"noCooldown\":" + std::string(mNoCooldown.load() ? "true" : "false");
	aJson += ",\"freePlanting\":" + std::string(mFreePlanting.load() ? "true" : "false");
	aJson += ",\"sunScoreMode\":" + std::string(mSunScoreMode.load() ? "true" : "false");
	aJson += ",\"godMode\":" + std::string(mGodMode.load() ? "true" : "false");
	aJson += ",\"pauseSpawning\":" + std::string(mPauseSpawning.load() ? "true" : "false");
	aJson += ",\"plantCountdown\":" + std::string(mShowPlantCountdown.load() ? "true" : "false");
	aJson += ",\"wavePrediction\":" + std::string(mShowWavePrediction.load() ? "true" : "false");
	aJson += "}";
	return aJson;
}

std::string WebControlServer::BuildResponse(int theStatus, const char* theStatusText,
	const std::string& theContentType, const std::string& theBody) const
{
	std::string aResponse = "HTTP/1.1 " + std::to_string(theStatus) + " " + theStatusText + "\r\n";
	aResponse += "Content-Type: " + theContentType + "\r\n";
	aResponse += "Content-Length: " + std::to_string(theBody.size()) + "\r\n";
	aResponse += "Cache-Control: no-store\r\n";
	aResponse += "Connection: close\r\n";
	aResponse += "\r\n";
	aResponse += theBody;
	return aResponse;
}

std::string WebControlServer::BuildIndexHtml() const
{
	return R"HTML(<!DOCTYPE html>
<html lang="zh-CN">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>PvZ 控制面板</title>
<style>
:root{color-scheme:dark}
*{box-sizing:border-box}
body{margin:0;padding:16px;font:15px/1.5 system-ui,-apple-system,"Segoe UI",sans-serif;
  background:#1a1d23;color:#e6e8eb}
h1{font-size:18px;margin:0 0 14px}
.card{background:#242830;border:1px solid #333844;border-radius:10px;padding:14px;margin-bottom:12px}
.card h2{font-size:13px;margin:0 0 10px;color:#9aa3af;font-weight:600;letter-spacing:.04em}
.stat{display:flex;justify-content:space-between;padding:5px 0;border-bottom:1px solid #2d323c}
.stat:last-child{border-bottom:0}
.stat span:first-child{color:#9aa3af}
.stat span:last-child{font-variant-numeric:tabular-nums;font-weight:600}
.row{display:flex;align-items:center;justify-content:space-between;padding:8px 0}
.switch{position:relative;width:46px;height:26px;flex:none}
.switch input{opacity:0;width:0;height:0}
.slider{position:absolute;inset:0;background:#3a404c;border-radius:26px;cursor:pointer;transition:.15s}
.slider:before{content:"";position:absolute;width:20px;height:20px;left:3px;top:3px;
  background:#fff;border-radius:50%;transition:.15s}
input:checked+.slider{background:#4caf50}
input:checked+.slider:before{transform:translateX(20px)}
input[type=range]{width:100%;margin:8px 0 4px;accent-color:#4caf50}
.speed-val{font-size:20px;font-weight:700;font-variant-numeric:tabular-nums}
.hint{color:#7a828e;font-size:12px;margin-top:8px}
.off{color:#e05252}
.warn{color:#e0a030;font-size:12px}
.btn{flex:1;padding:9px 0;border:1px solid #3a404c;border-radius:8px;background:#2d323c;
  color:#e6e8eb;font:inherit;cursor:pointer;transition:.12s}
.btn:hover{background:#3a404c}
.btn:active{transform:scale(.97)}
.btn-warn{border-color:#7a4a2a;background:#3a2a20}
.btn-warn:hover{background:#4a3426}
</style>
</head>
<body>
<h1>植物大战僵尸 · 控制面板</h1>

<div class="card">
  <h2>游戏状态</h2>
  <div class="stat"><span>阳光</span><span id="sun">-</span></div>
  <div class="stat"><span>关卡</span><span id="level">-</span></div>
  <div class="stat"><span>波次</span><span id="wave">-</span></div>
  <div class="stat"><span>僵尸</span><span id="zombies">-</span></div>
  <div class="stat"><span>植物</span><span id="plants">-</span></div>
  <div class="stat"><span>状态</span><span id="scene">-</span></div>
</div>

<div class="card">
  <h2>作弊功能</h2>
  <div class="row">
    <span>自动捡阳光</span>
    <label class="switch"><input type="checkbox" id="auto"><span class="slider"></span></label>
  </div>
  <div class="row">
    <span>显示血条</span>
    <label class="switch"><input type="checkbox" id="bars"><span class="slider"></span></label>
  </div>
  <div class="row">
    <span>子弹伤害值</span>
    <label class="switch"><input type="checkbox" id="proj"><span class="slider"></span></label>
  </div>
  <div class="row">
    <span>伤害飘字</span>
    <label class="switch"><input type="checkbox" id="dmgtext"><span class="slider"></span></label>
  </div>
  <div class="row">
    <span>种植冷却</span>
    <label class="switch"><input type="checkbox" id="cooldown"><span class="slider"></span></label>
  </div>
  <div class="row">
    <span>无限阳光 <span id="sunNote" class="warn"></span></span>
    <label class="switch"><input type="checkbox" id="infsun"><span class="slider"></span></label>
  </div>
  <div class="row">
    <span>种植无冷却</span>
    <label class="switch"><input type="checkbox" id="nocd"><span class="slider"></span></label>
  </div>
  <div class="row">
    <span>种植不消耗阳光</span>
    <label class="switch"><input type="checkbox" id="freeplant"><span class="slider"></span></label>
  </div>
  <div class="row">
    <span>植物无敌</span>
    <label class="switch"><input type="checkbox" id="god"><span class="slider"></span></label>
  </div>
  <div class="row">
    <span>暂停刷怪</span>
    <label class="switch"><input type="checkbox" id="pausespawn"><span class="slider"></span></label>
  </div>
  <div class="row">
    <span>植物倒计时</span>
    <label class="switch"><input type="checkbox" id="plantcd"><span class="slider"></span></label>
  </div>
  <div class="row">
    <span>出怪预测</span>
    <label class="switch"><input type="checkbox" id="wavepred"><span class="slider"></span></label>
  </div>
  <div class="row" style="gap:8px">
    <button id="btnClear" class="btn">清场</button>
    <button id="btnWin" class="btn btn-warn">直接通关</button>
  </div>
  <div class="row" style="display:block">
    <div style="display:flex;justify-content:space-between;align-items:baseline">
      <span>倍速</span><span class="speed-val"><span id="speedVal">1</span>x</span>
    </div>
    <input type="range" id="speed" min="1" max="32" step="1" value="1">
    <div class="hint">键盘 F1 - F12 仍然可用</div>
  </div>
</div>

<script>
const $ = id => document.getElementById(id);
const SCENES = {0:'加载中',1:'主菜单',2:'关卡开场',3:'游戏中',4:'僵尸胜利',5:'结算',6:'制作人员',7:'挑战'};

async function set(params){
  try { await fetch('/api/set?' + params); } catch(e) {}
}
function pushAuto(){ set('auto=' + ($('auto').checked ? 1 : 0)); }
function pushBars(){ set('bars=' + ($('bars').checked ? 1 : 0)); }
function pushProj(){ set('proj=' + ($('proj').checked ? 1 : 0)); }
function pushDmgText(){ set('dmgtext=' + ($('dmgtext').checked ? 1 : 0)); }
function pushCooldown(){ set('cooldown=' + ($('cooldown').checked ? 1 : 0)); }
function pushInfSun(){ set('infsun=' + ($('infsun').checked ? 1 : 0)); }
function pushNoCd(){ set('nocd=' + ($('nocd').checked ? 1 : 0)); }
function pushFreePlant(){ set('freeplant=' + ($('freeplant').checked ? 1 : 0)); }
function pushGod(){ set('god=' + ($('god').checked ? 1 : 0)); }
function pushPauseSpawn(){ set('pausespawn=' + ($('pausespawn').checked ? 1 : 0)); }
function pushPlantCd(){ set('plantcd=' + ($('plantcd').checked ? 1 : 0)); }
function pushWavePred(){ set('wavepred=' + ($('wavepred').checked ? 1 : 0)); }
function pushSpeed(){ set('speed=' + $('speed').value); }

$('auto').addEventListener('change', pushAuto);
$('bars').addEventListener('change', pushBars);
$('proj').addEventListener('change', pushProj);
$('dmgtext').addEventListener('change', pushDmgText);
$('cooldown').addEventListener('change', pushCooldown);
$('infsun').addEventListener('change', pushInfSun);
$('nocd').addEventListener('change', pushNoCd);
$('freeplant').addEventListener('change', pushFreePlant);
$('god').addEventListener('change', pushGod);
$('pausespawn').addEventListener('change', pushPauseSpawn);
$('plantcd').addEventListener('change', pushPlantCd);
$('wavepred').addEventListener('change', pushWavePred);
// 一次性动作：需要二次确认，避免误触
$('btnClear').addEventListener('click', () => {
  if (confirm('清场：杀死当前所有僵尸？')) set('clear=1');
});
$('btnWin').addEventListener('click', () => {
  if (confirm('直接通关：立即结束本关？')) set('win=1');
});
$('speed').addEventListener('input', () => { $('speedVal').textContent = $('speed').value; });
$('speed').addEventListener('change', pushSpeed);

async function poll(){
  try {
    const r = await fetch('/api/state');
    const s = await r.json();
    $('sun').textContent = s.sun;
    $('level').textContent = s.hasBoard ? s.level : '-';
    $('wave').textContent = s.hasBoard ? (s.wave + ' / ' + s.waves) : '-';
    $('zombies').textContent = s.zombies;
    $('plants').textContent = s.plants;
    $('scene').textContent = s.paused ? '已暂停' : (SCENES[s.scene] || ('场景 ' + s.scene));
    if (document.activeElement !== $('auto'))   $('auto').checked = s.autoSun;
    if (document.activeElement !== $('bars'))   $('bars').checked = s.healthBars;
    if (document.activeElement !== $('proj'))   $('proj').checked = s.projDamage;
    if (document.activeElement !== $('dmgtext')) $('dmgtext').checked = s.damageText;
    if (document.activeElement !== $('cooldown')) $('cooldown').checked = s.cooldown;
    if (document.activeElement !== $('infsun')) $('infsun').checked = s.infiniteSun;
    if (document.activeElement !== $('nocd'))   $('nocd').checked = s.noCooldown;
    if (document.activeElement !== $('freeplant')) $('freeplant').checked = s.freePlanting;
    if (document.activeElement !== $('god'))       $('god').checked = s.godMode;
    if (document.activeElement !== $('pausespawn')) $('pausespawn').checked = s.pauseSpawning;
    if (document.activeElement !== $('plantcd'))   $('plantcd').checked = s.plantCountdown;
    if (document.activeElement !== $('wavepred'))  $('wavepred').checked = s.wavePrediction;
    // 小游戏关提示：无限阳光在此关卡不会生效
    $('sunNote').textContent = (s.sunScoreMode && s.infiniteSun) ? '（本关已自动停用）' : '';
    if (document.activeElement !== $('speed')) {
      $('speed').value = s.speed;
      $('speedVal').textContent = s.speed;
    }
  } catch(e) {
    $('scene').innerHTML = '<span class="off">连接断开</span>';
  }
}
setInterval(poll, 500);
poll();
</script>
</body>
</html>
)HTML";
}

void WebControlServer::PollCommands()
{
	// 仅主线程调用：把网页请求落到游戏状态上
	int aSpeed = mPendingSpeed.exchange(-1);
	if (aSpeed >= 1 && mApp)
	{
		mApp->mGameSpeed = aSpeed;
		mGameSpeed.store(aSpeed);
	}

	int aAuto = mPendingAutoSun.exchange(-1);
	if (aAuto >= 0 && mApp)
	{
		mApp->mAutoCollectSun = (aAuto != 0);
		mAutoCollectSun.store(mApp->mAutoCollectSun);
	}

	int aBars = mPendingHealthBars.exchange(-1);
	if (aBars >= 0 && mApp)
	{
		mApp->mShowHealthBars = (aBars != 0);
		mShowHealthBars.store(mApp->mShowHealthBars);
	}

	int aProj = mPendingProjDamage.exchange(-1);
	if (aProj >= 0 && mApp)
	{
		mApp->mShowProjectileDamage = (aProj != 0);
		mShowProjectileDamage.store(mApp->mShowProjectileDamage);
	}

	int aDmgText = mPendingDamageText.exchange(-1);
	if (aDmgText >= 0 && mApp)
	{
		mApp->mShowDamageText = (aDmgText != 0);
		mShowDamageText.store(mApp->mShowDamageText);
	}

	int aCooldown = mPendingCooldown.exchange(-1);
	if (aCooldown >= 0 && mApp)
	{
		mApp->mShowCooldown = (aCooldown != 0);
		mShowCooldown.store(mApp->mShowCooldown);
	}

	int aInfSun = mPendingInfiniteSun.exchange(-1);
	if (aInfSun >= 0 && mApp)
	{
		mApp->mInfiniteSun = (aInfSun != 0);
		mInfiniteSun.store(mApp->mInfiniteSun);
	}

	int aNoCd = mPendingNoCooldown.exchange(-1);
	if (aNoCd >= 0 && mApp)
	{
		mApp->mNoCooldown = (aNoCd != 0);
		mNoCooldown.store(mApp->mNoCooldown);
	}

	int aFreePlant = mPendingFreePlanting.exchange(-1);
	if (aFreePlant >= 0 && mApp)
	{
		mApp->mFreePlanting = (aFreePlant != 0);
		mFreePlanting.store(mApp->mFreePlanting);
	}

	int aGod = mPendingGodMode.exchange(-1);
	if (aGod >= 0 && mApp)
	{
		mApp->mGodMode = (aGod != 0);
		mGodMode.store(mApp->mGodMode);
	}

	int aPauseSpawn = mPendingPauseSpawn.exchange(-1);
	if (aPauseSpawn >= 0 && mApp)
	{
		mApp->mPauseSpawning = (aPauseSpawn != 0);
		mPauseSpawning.store(mApp->mPauseSpawning);
	}

	int aPlantCd = mPendingPlantCountdown.exchange(-1);
	if (aPlantCd >= 0 && mApp)
	{
		mApp->mShowPlantCountdown = (aPlantCd != 0);
		mShowPlantCountdown.store(mApp->mShowPlantCountdown);
	}

	int aWavePred = mPendingWavePrediction.exchange(-1);
	if (aWavePred >= 0 && mApp)
	{
		mApp->mShowWavePrediction = (aWavePred != 0);
		mShowWavePrediction.store(mApp->mShowWavePrediction);
	}

	// 一次性动作：必须在主线程执行
	int aWin = mPendingWinLevel.exchange(-1);
	if (aWin >= 0)
	{
		bool aOk = mApp && mApp->mBoard && mApp->mBoard->WinLevelNow();
		PvzpLogLn("Web: win level request {}", aOk ? "applied" : "rejected");
	}

	int aClear = mPendingClearZombies.exchange(-1);
	if (aClear >= 0)
	{
		bool aOk = mApp && mApp->mBoard && mApp->mGameScene == GameScenes::SCENE_PLAYING;
		if (aOk)
			mApp->mBoard->ClearAllZombies();
		PvzpLogLn("Web: clear zombies request {}", aOk ? "applied" : "rejected");
	}

	// 同步键盘改动的状态回网页
	if (mApp)
	{
		if (mAutoCollectSun.load() != mApp->mAutoCollectSun)
			mAutoCollectSun.store(mApp->mAutoCollectSun);
		if (mShowHealthBars.load() != mApp->mShowHealthBars)
			mShowHealthBars.store(mApp->mShowHealthBars);
		if (mGameSpeed.load() != mApp->mGameSpeed)
			mGameSpeed.store(mApp->mGameSpeed);
		if (mShowProjectileDamage.load() != mApp->mShowProjectileDamage)
			mShowProjectileDamage.store(mApp->mShowProjectileDamage);
		if (mShowDamageText.load() != mApp->mShowDamageText)
			mShowDamageText.store(mApp->mShowDamageText);
		if (mShowCooldown.load() != mApp->mShowCooldown)
			mShowCooldown.store(mApp->mShowCooldown);
		if (mInfiniteSun.load() != mApp->mInfiniteSun)
			mInfiniteSun.store(mApp->mInfiniteSun);
		if (mNoCooldown.load() != mApp->mNoCooldown)
			mNoCooldown.store(mApp->mNoCooldown);
		if (mFreePlanting.load() != mApp->mFreePlanting)
			mFreePlanting.store(mApp->mFreePlanting);
		if (mGodMode.load() != mApp->mGodMode)
			mGodMode.store(mApp->mGodMode);
		if (mPauseSpawning.load() != mApp->mPauseSpawning)
			mPauseSpawning.store(mApp->mPauseSpawning);
		if (mShowPlantCountdown.load() != mApp->mShowPlantCountdown)
			mShowPlantCountdown.store(mApp->mShowPlantCountdown);
		if (mShowWavePrediction.load() != mApp->mShowWavePrediction)
			mShowWavePrediction.store(mApp->mShowWavePrediction);
	}
}

void WebControlServer::PublishState()
{
	// 仅主线程调用：把游戏状态写进原子量供网页读取
	if (!mApp)
		return;

	mState.mGameMode.store(static_cast<int>(mApp->mGameMode));
	mState.mGameScene.store(static_cast<int>(mApp->mGameScene));

	Board* aBoard = mApp->mBoard;
	mState.mHasBoard.store(aBoard != nullptr);
	if (!aBoard)
		return;

	// 网页据此提示「无限阳光在此关卡已自动失效」
	mSunScoreMode.store(aBoard->IsSunScoreGameMode());

	mState.mSunMoney.store(aBoard->mSunMoney);
	mState.mLevel.store(aBoard->mLevel);
	mState.mCurrentWave.store(aBoard->mCurrentWave);
	mState.mNumWaves.store(aBoard->mNumWaves);
	mState.mPaused.store(aBoard->mPaused);

	int aZombies = 0;
	for (Zombie* aZombie : aBoard->mZombies)
	{
		if (!aZombie->mDead && !aZombie->IsDeadOrDying())
			aZombies++;
	}
	mState.mZombieCount.store(aZombies);

	int aPlants = 0;
	for (Plant* aPlant : aBoard->mPlants)
	{
		if (!aPlant->mDead)
			aPlants++;
	}
	mState.mPlantCount.store(aPlants);
}
