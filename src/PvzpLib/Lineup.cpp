/*
 * 本局阵容数据收集实现。
 *
 * 植物与僵尸的血量、速度都不是数据表字段，而是硬编码在 PlantInitialize /
 * ZombieInitialize / PickRandomSpeed 里。这里按同样的规则提供只读表，
 * 方便在不创建实体对象的情况下取到静态属性。
 */

#include "Lineup.h"

#include "../LawnApp.h"
#include "../Lawn/Board.h"
#include "../Lawn/Plant.h"
#include "../Lawn/Zombie.h"
#include "../Lawn/SeedPacket.h"
#include "../Lawn/Projectile.h"
#include "../ConstEnums.h"
#include "PvzpStringFile.h"

#include <algorithm>
#include <cstdio>
#include <format>
#include <string>
#include <string_view>

std::string PvzpJsonEscape(std::string_view theText)
{
	std::string aOut;
	aOut.reserve(theText.size() + 8);
	for (unsigned char aChar : theText)
	{
		switch (aChar)
		{
		case '"':	aOut += "\\\""; break;
		case '\\':	aOut += "\\\\"; break;
		case '\n':	aOut += "\\n"; break;
		case '\r':	aOut += "\\r"; break;
		case '\t':	aOut += "\\t"; break;
		default:
			// 控制字符必须转义；UTF-8 多字节序列（>= 0x80）原样透传
			if (aChar < 0x20)
				aOut += std::format("\\u{:04x}", aChar);
			else
				aOut += static_cast<char>(aChar);
			break;
		}
	}
	return aOut;
}

int PvzpGetPlantHealth(int theSeedType)
{
	// 与 PlantInitialize 中的赋值保持一致（Plant.cpp:133, 289-461）
	switch (static_cast<SeedType>(theSeedType))
	{
	case SeedType::SEED_WALLNUT:
	case SeedType::SEED_EXPLODE_O_NUT:
	case SeedType::SEED_GIANT_WALLNUT:
	case SeedType::SEED_PUMPKINSHELL:
		return 4000;
	case SeedType::SEED_TALLNUT:
		return 8000;
	case SeedType::SEED_GARLIC:
		return 400;
	case SeedType::SEED_SPIKEROCK:
		return 450;
	default:
		return 300;
	}
}

PvzpZombieStats PvzpGetZombieStats(int theSeedType)
{
	// 血量与 ZombieInitialize 一致（Zombie.cpp:239 起）；速度取 PickRandomSpeed
	// 的区间（Zombie.cpp:1168-1230）。单位：像素/tick
	PvzpZombieStats aStats{270, 0, 0, 0, 0.23f, 0.37f};

	switch (static_cast<ZombieType>(theSeedType))
	{
	case ZombieType::ZOMBIE_TRAFFIC_CONE:
		aStats.mHelm = 370;
		break;
	case ZombieType::ZOMBIE_PAIL:
		aStats.mHelm = 1100;
		break;
	case ZombieType::ZOMBIE_DOOR:
		aStats.mShield = 1100;
		break;
	case ZombieType::ZOMBIE_YETI:
		aStats.mBody = 1350;
		aStats.mSpeedMin = aStats.mSpeedMax = 0.4f;
		break;
	case ZombieType::ZOMBIE_LADDER:
		aStats.mBody = 500;
		aStats.mShield = 500;
		aStats.mSpeedMin = 0.79f;
		aStats.mSpeedMax = 0.81f;
		break;
	case ZombieType::ZOMBIE_BUNGEE:
		aStats.mBody = 450;
		aStats.mSpeedMin = aStats.mSpeedMax = 0.0f;	// 垂直移动，无水平速度
		break;
	case ZombieType::ZOMBIE_FOOTBALL:
		aStats.mHelm = 1400;
		aStats.mSpeedMin = 0.66f;
		aStats.mSpeedMax = 0.68f;
		break;
	case ZombieType::ZOMBIE_DIGGER:
		aStats.mHelm = 100;
		break;
	case ZombieType::ZOMBIE_POLEVAULTER:
	case ZombieType::ZOMBIE_DOLPHIN_RIDER:
	case ZombieType::ZOMBIE_JACK_IN_THE_BOX:
	case ZombieType::ZOMBIE_POGO:
	case ZombieType::ZOMBIE_DANCER:
		aStats.mBody = 500;
		if (theSeedType == ZombieType::ZOMBIE_POLEVAULTER ||
			theSeedType == ZombieType::ZOMBIE_JACK_IN_THE_BOX)
		{
			aStats.mSpeedMin = 0.66f;
			aStats.mSpeedMax = 0.68f;
		}
		else
		{
			aStats.mSpeedMin = aStats.mSpeedMax = 0.45f;
		}
		break;
	case ZombieType::ZOMBIE_BACKUP_DANCER:
	case ZombieType::ZOMBIE_FLAG:
		aStats.mSpeedMin = aStats.mSpeedMax = 0.45f;
		break;
	case ZombieType::ZOMBIE_GARGANTUAR:
		aStats.mBody = 3000;
		break;
	case ZombieType::ZOMBIE_REDEYE_GARGANTUAR:
		aStats.mBody = 6000;
		break;
	case ZombieType::ZOMBIE_ZAMBONI:
	case ZombieType::ZOMBIE_CATAPULT:
		aStats.mBody = (theSeedType == ZombieType::ZOMBIE_ZAMBONI) ? 1350 : 850;
		break;
	case ZombieType::ZOMBIE_BOBSLED:
		aStats.mHelm = 300;
		aStats.mSpeedMin = aStats.mSpeedMax = 0.6f;
		break;
	case ZombieType::ZOMBIE_NEWSPAPER:
		aStats.mShield = 150;
		// 读报时慢，报纸被打掉后暴走（PickRandomSpeed 的 PHASE_NEWSPAPER_MAD 分支）
		aStats.mSpeedMin = 0.23f;
		aStats.mSpeedMax = 0.91f;
		break;
	case ZombieType::ZOMBIE_BALLOON:
		aStats.mFlying = 20;
		break;
	case ZombieType::ZOMBIE_SNORKEL:
		aStats.mSpeedMin = 0.66f;
		aStats.mSpeedMax = 0.68f;
		break;
	case ZombieType::ZOMBIE_BOSS:
		aStats.mBody = 40000;
		aStats.mSpeedMin = aStats.mSpeedMax = 0.0f;
		break;
	case ZombieType::ZOMBIE_WALLNUT_HEAD:
		aStats.mHelm = 1100;
		break;
	case ZombieType::ZOMBIE_TALLNUT_HEAD:
		aStats.mHelm = 2200;
		break;
	case ZombieType::ZOMBIE_JALAPENO_HEAD:
		aStats.mBody = 500;
		break;
	default:
		break;
	}
	return aStats;
}

namespace
{
	// 植物的子弹类型与每周期发数。映射来自 Plant::Fire（Plant.cpp:4480 起），
	// 多段射击来自 UpdateShooter / UpdateShooting（Plant.cpp:945-996, 3233-3239）
	struct PlantAttack
	{
		ProjectileType	mType;
		int				mShots;
	};

	PlantAttack GetPlantAttack(SeedType theSeedType)
	{
		switch (theSeedType)
		{
		case SeedType::SEED_PEASHOOTER:
			return {ProjectileType::PROJECTILE_PEA, 1};
		case SeedType::SEED_REPEATER:
		case SeedType::SEED_LEFTPEATER:
		case SeedType::SEED_SPLITPEA:
			return {ProjectileType::PROJECTILE_PEA, 2};
		case SeedType::SEED_THREEPEATER:
			return {ProjectileType::PROJECTILE_PEA, 3};
		case SeedType::SEED_GATLINGPEA:
			return {ProjectileType::PROJECTILE_PEA, 4};
		case SeedType::SEED_SNOWPEA:
			return {ProjectileType::PROJECTILE_SNOWPEA, 1};
		case SeedType::SEED_PUFFSHROOM:
		case SeedType::SEED_SCAREDYSHROOM:
		case SeedType::SEED_SEASHROOM:
			return {ProjectileType::PROJECTILE_PUFF, 1};
		case SeedType::SEED_CACTUS:
		case SeedType::SEED_CATTAIL:
			return {ProjectileType::PROJECTILE_SPIKE, 1};
		case SeedType::SEED_CABBAGEPULT:
			return {ProjectileType::PROJECTILE_CABBAGE, 1};
		case SeedType::SEED_KERNELPULT:
			return {ProjectileType::PROJECTILE_KERNEL, 1};
		case SeedType::SEED_MELONPULT:
			return {ProjectileType::PROJECTILE_MELON, 1};
		case SeedType::SEED_WINTERMELON:
			return {ProjectileType::PROJECTILE_WINTERMELON, 1};
		case SeedType::SEED_COBCANNON:
			return {ProjectileType::PROJECTILE_COBBIG, 1};
		case SeedType::SEED_STARFRUIT:
			return {ProjectileType::PROJECTILE_STAR, 5};
		default:
			return {ProjectileType::PROJECTILE_PEA, 0};	// 0 表示非射手
		}
	}

	// 一次性/爆炸类植物的固定伤害（不在子弹表里，硬编码 1800）
	bool IsExplosivePlant(SeedType theSeedType)
	{
		return theSeedType == SeedType::SEED_CHERRYBOMB ||
			theSeedType == SeedType::SEED_JALAPENO ||
			theSeedType == SeedType::SEED_DOOMSHROOM ||
			theSeedType == SeedType::SEED_ICESHROOM ||
			theSeedType == SeedType::SEED_SQUASH;
	}

	std::string TranslateName(const char* theKey)
	{
		if (!theKey)
			return "";
		std::string aRaw = std::format("[{}]", theKey);
		// PvzpStringTranslate 只处理以 [ 开头的整串，缺失时返回 <Missing KEY>，
		// 这里回退到原始键名
		auto aTranslated = PvzpStringTryTranslate(aRaw);
		return std::string(aTranslated.value_or(std::string_view(theKey)));
	}
}

std::string PvzpBuildLineupJson(Board* theBoard)
{
	if (!theBoard || !theBoard->mApp)
		return "{\"available\":false}";

	LawnApp* aApp = theBoard->mApp;
	std::string aJson = "{\"available\":true";

	// ---- 关卡信息 ----
	aJson += ",\"level\":{";
	aJson += std::format("\"no\":{}", theBoard->mLevel);
	aJson += std::format(",\"mode\":{}", static_cast<int>(aApp->mGameMode));
	aJson += std::format(",\"firstTimeAdventure\":{}", aApp->IsFirstTimeAdventureMode() ? "true" : "false");
	aJson += std::format(",\"isNight\":{}", theBoard->StageIsNight() ? "true" : "false");
	aJson += std::format(",\"hasPool\":{}", theBoard->StageHasPool() ? "true" : "false");
	aJson += std::format(",\"hasFog\":{}", theBoard->StageHasFog() ? "true" : "false");
	aJson += std::format(",\"hasRoof\":{}", theBoard->StageHasRoof() ? "true" : "false");
	aJson += std::format(",\"hasGraveStones\":{}", theBoard->StageHasGraveStones() ? "true" : "false");
	aJson += std::format(",\"rows\":{}", theBoard->StageHas6Rows() ? 6 : 5);
	aJson += std::format(",\"numWaves\":{}", theBoard->mNumWaves);
	aJson += "}";

	// ---- 槽位 ----
	int aSlots = theBoard->mSeedBank ? theBoard->mSeedBank->mNumPackets : 0;
	aJson += std::format(",\"slots\":{}", aSlots);

	// ---- 可选植物 ----
	aJson += ",\"plants\":[";
	bool aFirstPlant = true;
	for (int i = 0; i < static_cast<int>(SeedType::NUM_SEEDS_IN_CHOOSER); i++)
	{
		SeedType aType = static_cast<SeedType>(i);
		if (aType == SeedType::SEED_IMITATER)
			continue;	// 模仿者单独处理
		if (!aApp->HasSeedType(aType))
			continue;
		// 白天关卡（含泳池、屋顶）的蘑菇种下即进入睡眠，只有带了咖啡豆才能作战，
		// 所以没解锁咖啡豆时不算可用植物
		if (Plant::IsNocturnal(aType) && !theBoard->StageIsNight() &&
			!aApp->HasSeedType(SeedType::SEED_INSTANT_COFFEE))
			continue;

		const PlantDefinition& aDef = GetPlantDefinition(aType);
		PlantAttack aAttack = GetPlantAttack(aType);

		int aDamage = 0;
		int aShots = aAttack.mShots;
		if (aShots > 0)
			aDamage = gProjectileDefinition[aAttack.mType].mDamage;
		else if (IsExplosivePlant(aType))
			aDamage = 1800;

		// 理论 DPS：伤害 × 每周期发数 / 周期秒数。周期 = mLaunchRate tick / 100
		float aDps = 0.0f;
		if (aShots > 0 && aDef.mLaunchRate > 0)
			aDps = static_cast<float>(aDamage * aShots) / (static_cast<float>(aDef.mLaunchRate) / 100.0f);

		if (!aFirstPlant)
			aJson += ",";
		aFirstPlant = false;

		aJson += "{";
		aJson += std::format("\"id\":{}", i);
		aJson += std::format(",\"name\":\"{}\"", PvzpJsonEscape(TranslateName(aDef.mPlantName)));
		aJson += std::format(",\"cost\":{}", Plant::GetCost(aType));
		// 冷却单位是 tick（1 秒 = 100 tick），换算成秒
		aJson += std::format(",\"cooldown\":{:.1f}", static_cast<float>(Plant::GetRefreshTime(aType)) / 100.0f);
		aJson += std::format(",\"hp\":{}", PvzpGetPlantHealth(i));
		aJson += std::format(",\"damage\":{}", aDamage);
		aJson += std::format(",\"shots\":{}", aShots);
		aJson += std::format(",\"dps\":{:.1f}", aDps);
		aJson += std::format(",\"shooter\":{}", aDef.mSubClass == PlantSubClass::SUBCLASS_SHOOTER ? "true" : "false");
		aJson += std::format(",\"nocturnal\":{}", Plant::IsNocturnal(aType) ? "true" : "false");
		aJson += std::format(",\"aquatic\":{}", Plant::IsAquatic(aType) ? "true" : "false");
		aJson += "}";
	}
	aJson += "]";

	// ---- 模仿者 ----
	aJson += std::format(",\"imitater\":{}", aApp->HasSeedType(SeedType::SEED_IMITATER) ? "true" : "false");

	// ---- 僵尸阵容：统计全部波次 ----
	int aCounts[NUM_ZOMBIE_TYPES] = {};
	int aTotal = 0;
	for (int aWave = 0; aWave < theBoard->mNumWaves && aWave < MAX_ZOMBIE_WAVES; aWave++)
	{
		for (int i = 0; i < MAX_ZOMBIES_IN_WAVE; i++)
		{
			ZombieType aType = theBoard->mZombiesInWave[aWave][i];
			if (aType == ZombieType::ZOMBIE_INVALID)
				break;
			if (aType < 0 || aType >= NUM_ZOMBIE_TYPES)
				continue;
			aCounts[aType]++;
			aTotal++;
		}
	}

	aJson += ",\"zombies\":[";
	bool aFirstZombie = true;
	for (int i = 0; i < NUM_ZOMBIE_TYPES; i++)
	{
		// 只输出本局实际会出现的类型（波次表里有，或关卡允许池里有）
		if (aCounts[i] == 0 && !theBoard->mZombieAllowed[i])
			continue;

		const ZombieDefinition& aDef = gZombieDefs[i];
		PvzpZombieStats aStats = PvzpGetZombieStats(i);

		if (!aFirstZombie)
			aJson += ",";
		aFirstZombie = false;

		aJson += "{";
		aJson += std::format("\"id\":{}", i);
		aJson += std::format(",\"name\":\"{}\"", PvzpJsonEscape(TranslateName(aDef.mZombieName)));
		aJson += std::format(",\"count\":{}", aCounts[i]);
		aJson += std::format(",\"body\":{}", aStats.mBody);
		aJson += std::format(",\"helm\":{}", aStats.mHelm);
		aJson += std::format(",\"shield\":{}", aStats.mShield);
		aJson += std::format(",\"flying\":{}", aStats.mFlying);
		aJson += std::format(",\"totalHp\":{}", aStats.mBody + aStats.mHelm + aStats.mShield + aStats.mFlying);
		// 速度换算成格/秒：1 格 80 像素，1 tick 10ms
		aJson += std::format(",\"speedMin\":{:.2f}", aStats.mSpeedMin * 1.25f);
		aJson += std::format(",\"speedMax\":{:.2f}", aStats.mSpeedMax * 1.25f);
		aJson += std::format(",\"weight\":{}", aDef.mPickWeight);
		aJson += "}";
	}
	aJson += "]";

	aJson += std::format(",\"zombieTotal\":{}", aTotal);
	aJson += "}";
	return aJson;
}
