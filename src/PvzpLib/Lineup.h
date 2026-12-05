/*
 * 本局阵容数据收集：把可用植物、僵尸阵容、关卡信息整理成 JSON，
 * 供网页面板展示与 AI 推荐使用。
 *
 * 所有函数都必须在主线程调用（它们直接读取 Board / LawnApp 的成员）。
 */

#ifndef PVZP_PVZPLIB_LINEUP_H
#define PVZP_PVZPLIB_LINEUP_H

#include <string>

class Board;

// JSON 字符串转义：处理 " \ 与控制字符，UTF-8 字节原样透传
std::string PvzpJsonEscape(std::string_view theText);

// 植物的静态生命值。PlantDefinition 没有 HP 字段，值硬编码在 PlantInitialize 里，
// 这里按同样的规则提供一份只读表
int PvzpGetPlantHealth(int theSeedType);

// 僵尸的静态属性：本体/头盔/护盾/飞行血量与基础速度区间。
// 血量硬编码在 ZombieInitialize，速度在 PickRandomSpeed，都不是数据表字段
struct PvzpZombieStats
{
	int		mBody;
	int		mHelm;
	int		mShield;
	int		mFlying;
	float	mSpeedMin;	// 像素/tick
	float	mSpeedMax;
};
PvzpZombieStats PvzpGetZombieStats(int theZombieType);

// 生成完整阵容 JSON（主线程调用）
std::string PvzpBuildLineupJson(Board* theBoard);

#endif
