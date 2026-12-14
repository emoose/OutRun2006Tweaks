#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <Windows.h>
#include <shellapi.h>
#include "hook_mgr.hpp"
#include "plugin.hpp"
#include "game_addrs.hpp"
#include <random>
#include <cmath>
#include <cstring>
#include <algorithm>
#include "upnp.hpp"
#include <WinSock2.h>
#include <fstream>
#include <wincrypt.h>

namespace Settings
{
	Setting<bool> RestoreJPClarissa{ "Misc", "RestoreJPClarissa", false,
		"Clarissa in O2SP arcade mode uses a different model in non-JP versions, this allows restoring the original JP model." };
	Setting<std::string> DemonwareServerOverride{ "Misc", "DemonwareServerOverride", "clarissa.port0.org",
		"Allows redirecting the Demonware master server to a custom server instead. This host should be hosting lobby/auth/STUN." };

	Setting<int> EnableHollyCourse2{ "Misc", "EnableHollyCourse2", 3,
		"Enables the second set of Holly missions (\"MIX 2 COURSE\") from the PSP version.",
		{ "Disable", "Unlocked with Holly 1 missions", "Unlocked after reaching rank A on Holly 1",
		  "Hidden until reaching rank A on Holly 1 (completion bonus!)" } };
	Setting<bool> SkipIntroLogos{ "Misc", "SkipIntroLogos", false,
		"Skips the beginning intro logos, saving a couple seconds from startup time. Can also be enabled via -SkipIntros launch parameter." };
	Setting<bool> DisableCountdownTimer{ "Misc", "DisableCountdownTimer", false,
		"Disables the countdown timer, may be useful for modders, or those who just want to take a leisurely drive. "
		"Can also be enabled via -OuttaTime launch parameter." };
	Setting<bool> EnableLevelSelect{ "Misc", "EnableLevelSelect", false,
		"Replaces the main menu with a debug level select, can be useful for quickly testing levels. "
		"Can also be enabled via -LevelSelect launch parameter." };
	Setting<bool> ShowOutRunMilesOnMenu{ "Misc", "ShowOutRunMilesOnMenu", true,
		"Changes the \"Not Signed In\" text to also display number of OutRun miles." };
	Setting<bool> AllowCharacterSelection{ "Misc", "AllowCharacterSelection", false,
		"Allows character model to be changed on the Edit License screen. New licenses start on a random character." };
#ifdef _DEBUG
	Setting<bool> AllowMultipleInstances{ "Misc", "AllowMultipleInstances", false,
		"Lets more than one copy of the game run at once. Give each copy its own NetworkPort." };
	Setting<int> NetworkPort{ "Misc", "NetworkPort", 41455,
		"UDP port the game listens on. Players without NetworkUseAdvertisedPort can only join a host on 41455.",
		Range<int>{ 1024, 65534 } };
	Setting<bool> NetworkUseAdvertisedPort{ "Misc", "NetworkUseAdvertisedPort", true,
		"Joins a host on the port it announced, instead of always 41455. Lets hosts use a NetworkPort other than 41455." };
	Setting<bool> NetworkTraceLog{ "Misc", "NetworkTraceLog", false,
		"Logs every network send, receive and peer lookup, for diagnosing join problems. Very noisy." };
	Setting<bool> NetworkFixLocalAddress{ "Misc", "NetworkFixLocalAddress", true,
		"Stops the game telling other players to reach it on an unconnected network adapter (169.254.x.x)." };
	Setting<std::string> NetworkLocalIP{ "Misc", "NetworkLocalIP", "",
		"Forces the address other players are told to use, eg. 192.168.0.140. Leave empty to detect it." };
#endif
	Setting<bool> AllowMalePassengers{ "Misc", "AllowMalePassengers", false,
		"Lets a guy ride along when a girl drives with AllowCharacterSelection. Guys borrow some of the girl passenger animations, with some swapped to be less gender-specific." };
	Setting<bool> RandomHighwayAnimSets{ "Misc", "RandomHighwayAnimSets", false,
		"Allows game to pick highway animations from other game modes at random, instead of just the one being played." };
	Setting<bool> ProtectLoginData{ "Misc", "ProtectLoginData", true,
		"Protects online login data by removing it from savegame files & encrypting against your Windows user account, making "
		"sure your login details won't be exposed if you share savegame files." };
	Setting<bool> DefaultManualTransmission{ "Controls", "DefaultManualTransmission", false,
		"Makes Manual Transmission the default selection in C2C menus." };

	Setting<bool> AutoDetectResolution{ "Window", "AutoDetectResolution", true,
		"If the outrun2006.ini file doesn't exist, changes games default 640x480 resolution to primary display resolution instead." };
}

class ProtectLoginData : public Hook
{
	// C2C saves plaintext online login details into SaveGame/Common.dat by default
	// It's not obvious this file contains login info though, so some might share it out freely
	// Now that online is restored those details could be extracted and reused
	// 
	// Instead of keeping it inside SaveGame/Common.dat, we'll store it in a seperate file next to game EXE
	// and zero-out the data inside Common.dat before it gets saved to disk
	// 
	// We'll also encrypt the data using CryptProtectData, which encrypts it against the users Windows account
	// So even if the file does get shared, it'd be difficult for others to be able to decrypt it
	const static inline std::string LoginDataFilename = "OnlineLoginData.dat";

	static void EncryptDataToFile(const uint8_t* inputData, int dataLength, const std::filesystem::path& outputFilePath)
	{
		DATA_BLOB inputBlob = { static_cast<DWORD>(dataLength), const_cast<BYTE*>(inputData) };
		DATA_BLOB outputBlob;

		if (!CryptProtectData(&inputBlob, L"OnlineLoginData", nullptr, nullptr, nullptr, 0, &outputBlob))
			throw std::runtime_error("CryptProtectData = false");
		else
		{
			std::ofstream outputFile(outputFilePath, std::ios::binary);
			if (outputFile.is_open())
			{
				outputFile.write((char*)outputBlob.pbData, outputBlob.cbData);
				outputFile.close();
			}
			LocalFree(outputBlob.pbData);
		}
	}

	static bool DecryptDataFromFile(uint8_t* outputData, int dataLength, const std::filesystem::path& inputFilePath)
	{
		if (!std::filesystem::exists(inputFilePath))
			return false;

		std::ifstream inputFile(inputFilePath, std::ios::binary | std::ios::ate);
		if (inputFile.is_open())
		{
			std::streamsize size = inputFile.tellg();
			inputFile.seekg(0, std::ios::beg);
			std::vector<char> encryptedData(size);
			if (inputFile.read(encryptedData.data(), size))
			{
				DATA_BLOB inputBlob = { static_cast<DWORD>(size), reinterpret_cast<BYTE*>(encryptedData.data()) };
				DATA_BLOB outputBlob;

				if (!CryptUnprotectData(&inputBlob, nullptr, nullptr, nullptr, nullptr, 0, &outputBlob))
					throw std::runtime_error("CryptUnprotectData = false");
				else
				{
					std::memcpy(outputData, outputBlob.pbData, std::min(int(outputBlob.cbData), dataLength));
					LocalFree(outputBlob.pbData);
					return true;
				}
			}
			inputFile.close();
		}
		
		return false;
	}

	inline static SafetyHookInline Sumo_CommonDat_Read_hook = {};
	static int Sumo_CommonDat_Read_dest()
	{
		auto ret = Sumo_CommonDat_Read_hook.call<int>();

		uint8_t* loginData = Module::exe_ptr<uint8_t>(0x3C205C);
		int loginDataLength = (0x10 * 8) + (8 * 8);

		try
		{
			DecryptDataFromFile(loginData, loginDataLength, Module::ExePath.parent_path() / LoginDataFilename);
		}
		catch (const std::exception& e)
		{
			memset(loginData, 0, loginDataLength);
			spdlog::error("ProtectLoginData: Failed to decrypt login data from {}: {}", LoginDataFilename, e.what());
		}

		return ret;
	}
	inline static SafetyHookInline Sumo_CommonDat_Write_hook = {};
	static int Sumo_CommonDat_Write_dest()
	{
		constexpr int loginDataLength = (0x10 * 8) + (8 * 8);
		uint8_t* loginData = Module::exe_ptr<uint8_t>(0x3C205C);

		uint8_t tempLoginData[loginDataLength];
		memcpy(tempLoginData, loginData, loginDataLength);

		try
		{
			EncryptDataToFile(loginData, loginDataLength, Module::ExePath.parent_path() / LoginDataFilename);
		}
		catch (const std::exception& e)
		{
			spdlog::error("ProtectLoginData: failed to encrypt login data to {} ({}), login details will be scrubbed from common.dat", LoginDataFilename, e.what());
		}

		SecureZeroMemory(loginData, loginDataLength);

		auto ret = Sumo_CommonDat_Write_hook.call<int>();

		memcpy(loginData, tempLoginData, loginDataLength);

		return ret;
	}
	inline static SafetyHookInline Sumo_CommonDat_WriteRaw_hook = {};
	static int Sumo_CommonDat_WriteRaw_dest()
	{
		constexpr int loginDataLength = (0x10 * 8) + (8 * 8);
		uint8_t* loginData = Module::exe_ptr<uint8_t>(0x3C205C);

		uint8_t tempLoginData[loginDataLength];
		memcpy(tempLoginData, loginData, loginDataLength);

		try
		{
			EncryptDataToFile(loginData, loginDataLength, Module::ExePath.parent_path() / LoginDataFilename);
		}
		catch (const std::exception& e)
		{
			spdlog::error("ProtectLoginData: failed to encrypt login data to {} ({}), login details will be scrubbed from common.dat", LoginDataFilename, e.what());
		}

		SecureZeroMemory(loginData, loginDataLength);

		auto ret = Sumo_CommonDat_WriteRaw_hook.call<int>();

		memcpy(loginData, tempLoginData, loginDataLength);

		return ret;
	}

public:
	std::string_view description() override
	{
		return "ProtectLoginData";
	}

	bool validate() override
	{
		return Settings::ProtectLoginData;
	}

	void declare_settings() override
	{
		Settings::ProtectLoginData.needs_restart();
		Settings::ProtectLoginData.hidden(true);
	}

	bool apply() override
	{
		constexpr int Sumo_CommonDat_Read_Addr = 0x16380;
		constexpr int Sumo_CommonDat_Write_Addr = 0x16420;
		constexpr int Sumo_CommonDat_WriteRaw_Addr = 0x164D0;

		Sumo_CommonDat_Read_hook = safetyhook::create_inline(Module::exe_ptr(Sumo_CommonDat_Read_Addr), Sumo_CommonDat_Read_dest);
		Sumo_CommonDat_Write_hook = safetyhook::create_inline(Module::exe_ptr(Sumo_CommonDat_Write_Addr), Sumo_CommonDat_Write_dest);
		Sumo_CommonDat_WriteRaw_hook = safetyhook::create_inline(Module::exe_ptr(Sumo_CommonDat_WriteRaw_Addr), Sumo_CommonDat_WriteRaw_dest);

		return true;
	}

	static ProtectLoginData instance;
};
ProtectLoginData ProtectLoginData::instance;

class PlaySegaJingle : public Hook
{
	inline static bool disableLooping = false;

	inline static SafetyHookMid begin = {};
	static void dest_begin(SafetyHookContext& ctx)
	{
		disableLooping = true;
		Game::adxPlay(0, 0x1D, 0);
	}

	inline static SafetyHookMid CSound__Play_LoopFlagOverride = {};
	static void CSound__Play_LoopFlagOverride_dest(SafetyHookContext& ctx)
	{
		if (disableLooping)
		{
			ctx.edx = 0;
			disableLooping = false;
		}
	}

public:
	std::string_view description() override
	{
		return "PlaySegaJingle";
	}

	bool validate() override
	{
		return
			(Settings::AllowFLAC && std::filesystem::exists(Module::ExePath.parent_path() / "Sound" / "sega441.flac")) ||
			std::filesystem::exists(Module::ExePath.parent_path() / "playsega.txt"); // allow playing the OGG version if txt file exists (maybe INI option later on)
	}

	bool apply() override
	{
		constexpr int SumoFrontEnd_state1_SegaBegin_HookAddr = 0x455AA;
		constexpr int CSound__Play_LoopFlagOverride_HookAddr = 0x12863;

		begin = safetyhook::create_mid(Module::exe_ptr(SumoFrontEnd_state1_SegaBegin_HookAddr), dest_begin);
		if (!begin)
			return false;

		CSound__Play_LoopFlagOverride = safetyhook::create_mid(Module::exe_ptr(CSound__Play_LoopFlagOverride_HookAddr), CSound__Play_LoopFlagOverride_dest);

		return !!begin && !!CSound__Play_LoopFlagOverride;
	}

	static PlaySegaJingle instance;
};
PlaySegaJingle PlaySegaJingle::instance;

class AllowCharacterSelection : public Hook
{
	inline static fn_1args_class Sumo_LicenseScreenChangeSelection = nullptr;

	inline static SafetyHookInline hook_orig = {};
	static void __fastcall destination(uint8_t* thisptr, void* unk, int button)
	{
		// not the actual names
		constexpr int BTN_DOWN = 4;
		constexpr int BTN_UP = 2;
		constexpr int SELECTION_PLAYERNAME = 0;
		constexpr int SELECTION_CHARACTER = 1;
		constexpr int SELECTION_NATIONALITY = 2;
		constexpr int SPRITES_CHARACTER = 5;

		int curSelection = *(DWORD*)(thisptr + 0x3C);

		if ((curSelection == SELECTION_PLAYERNAME && button == BTN_DOWN) || // If playername selected and user pressed down
			(curSelection == SELECTION_NATIONALITY && button == BTN_UP)) // Or nationality selected and user pressed up...
		{
			// Change selection to character switcher
			*(DWORD*)(thisptr + 0x3C) = SELECTION_CHARACTER;
			Sumo_LicenseScreenChangeSelection(thisptr, 0, (void*)SPRITES_CHARACTER);
			return;
		}

		hook_orig.thiscall(thisptr, button);
	}

	// Runs when the license select menus give a new profile its default name. The
	// license screen copies these profile fields into its selections when it opens.
	static constexpr int CharacterSlotCount = 6;   // 2 x 3 grid on the license screen
	static constexpr int NationalityCount = 26;    // 4 column grid, last row half full
	static constexpr int SymbolCount = 12;         // 3 column grid, 4 rows
	inline static int* PlayerCharaIdx = nullptr;
	inline static int* PlayerNationality = nullptr;
	inline static int* PlayerSymbol = nullptr;

	// partner_char_tbl: the passenger slot for each driver slot, in 3 columns for groups
	// of game modes. Slots 0 to 2 are the guys and 3 to 5 the girls.
	// These values switch each guy to a girl other than the driver.
	static constexpr int PartnerTable_Addr = 0x2AF268;
	static constexpr int GirlDriverPartners[3][3] = {
		{ 4, 4, 5 },   // slot 3, Jennifer
		{ 5, 5, 3 },   // slot 4, Clarissa
		{ 3, 3, 4 },   // slot 5
	};

	// Other players' cars in versus races (LinkPlCar events, slots 9 up) are drawn by the
	// traffic car code, whose drivers are low detail models: driver_model_tbl holds 5 LODs
	// for each of the six characters, in driver table order. Each player already sends
	// their character slot in SumoNet_PlayerInfo, but in online races (game_mode 4, set
	// only by Sel_Finish_Init for a network lobby) DispOthcarBodyDriver always draws the
	// first character. It does the same in game_mode 3, which is the attract demo.
	static constexpr int GameModeOnlineRace = 4;
	static constexpr int DriverKindForSlot[CharacterSlotCount] = { 0, 1, 2, 4, 3, 5 }; // as get_load_driver_chrset reorders it

	static int remote_character(int carId)
	{
		CommRaceCarTable* table = Game::g_CommRaceCarTable;
		if (carId < 0 || carId >= 8 || carId >= table->count_0)
			return -1;

		const CommRaceCar& car = table->cars_4[carId];
		if (!car.peer_0)
			return -1;

		for (int p = 0; p < car.peer_0->player_count_18 && p < 4; p++)
		{
			const SumoNet_PlayerInfo& player = car.peer_0->players_20[p];
			if (strncmp(player.tag_0, car.tag_B, sizeof(car.tag_B)) == 0)
				return player.player_char_6C;
		}
		return -1;
	}

	static constexpr int LinkCarFirstEvent = 9;      // event 8 is the local car
	static constexpr int DriverModelLodCount = 5;
	inline static uint32_t* driver_model_tbl = nullptr;

	static bool is_remote_player_car(EVWORK_CAR* car)
	{
		int count = Game::g_CommRaceCarTable->count_0;
		for (int i = 0; i < count - 1; i++)
			if (Game::event(LinkCarFirstEvent + i)->data<EVWORK_CAR>() == car)
				return true;
		return false;
	}

	// At 0x4AD866, the versus mode branch of DispOthcarBodyDriver: esi is the car, bl its
	// LOD level and edx the first character's model for that LOD
	inline static SafetyHookMid VsDriverModel_hook = {};
	static void VsDriverModel_dest(SafetyHookContext& ctx)
	{
		auto* car = reinterpret_cast<EVWORK_CAR*>(ctx.esi);
		if (*Game::game_mode != GameModeOnlineRace || !is_remote_player_car(car))
			return;

		int slot = remote_character(car->car_id_10);
		if (slot < 0 || slot >= CharacterSlotCount)
			return;

		int lod = int8_t(ctx.ebx & 0xFF);
		if (lod < 0 || lod >= DriverModelLodCount)
			return;
		ctx.edx = driver_model_tbl[DriverKindForSlot[slot] * DriverModelLodCount + lod];
	}

	// Characters 1 to 5 are in obj_driver_special (xmt 200), which CtrlGameFileLoad only
	// loads when a stage has special traffic drivers. At 0x49BF21 eax holds that flag, and
	// it's forced on in online races so the other players' drivers have models to draw.
	inline static SafetyHookMid LoadSpecialDrivers_hook = {};
	static void LoadSpecialDrivers_dest(SafetyHookContext& ctx)
	{
		if (*Game::game_mode == GameModeOnlineRace)
			ctx.eax = 1;
	}

	inline static SafetyHookMid NewLicense_hook = {};
	inline static SafetyHookMid NewLicense2_hook = {};
	static void NewLicense_dest(SafetyHookContext& ctx)
	{
		std::random_device rd;
		std::mt19937 gen(rd());
		*PlayerCharaIdx = std::uniform_int_distribution<>(0, CharacterSlotCount - 1)(gen);
		*PlayerNationality = std::uniform_int_distribution<>(0, NationalityCount - 1)(gen);
		*PlayerSymbol = std::uniform_int_distribution<>(0, SymbolCount - 1)(gen);
	}

public:
	std::string_view description() override
	{
		return "AllowCharacterSelection";
	}

	bool validate() override
	{
		return Settings::AllowCharacterSelection;
	}

	void declare_settings() override
	{
		Settings::AllowCharacterSelection.needs_restart();
		Settings::AllowCharacterSelection.hidden(true);
		Settings::AllowMalePassengers.needs_restart();
		Settings::AllowMalePassengers.hidden(true);
	}

	bool apply() override
	{
		Sumo_LicenseScreenChangeSelection = Module::fn_ptr<fn_1args_class>(0xDD990);

		constexpr int Sumo_CharacterSelectBtnPress_Addr = 0xDDC50;
		hook_orig = safetyhook::create_inline(Module::exe_ptr(Sumo_CharacterSelectBtnPress_Addr), destination);

		PlayerCharaIdx = Module::exe_ptr<int>(0x3C2400);
		PlayerNationality = Module::exe_ptr<int>(0x3C23FC);
		PlayerSymbol = Module::exe_ptr<int>(0x3C23F8);
		constexpr int NewLicense_DefaultNameSet_Addr = 0xE1F17;
		constexpr int NewLicense2_DefaultNameSet_Addr = 0xE2C61;
		NewLicense_hook = safetyhook::create_mid(Module::exe_ptr(NewLicense_DefaultNameSet_Addr), NewLicense_dest);
		NewLicense2_hook = safetyhook::create_mid(Module::exe_ptr(NewLicense2_DefaultNameSet_Addr), NewLicense_dest);

		driver_model_tbl = Module::exe_ptr<uint32_t>(0x1C460C);
		constexpr int DispOthcarBodyDriver_VsModel_Addr = 0xAD866;
		VsDriverModel_hook = safetyhook::create_mid(Module::exe_ptr(DispOthcarBodyDriver_VsModel_Addr), VsDriverModel_dest);

		constexpr int CtrlGameFileLoad_SpecialDriversCheck_Addr = 0x9BF21;
		LoadSpecialDrivers_hook = safetyhook::create_mid(Module::exe_ptr(CtrlGameFileLoad_SpecialDriversCheck_Addr), LoadSpecialDrivers_dest);

		if (!Settings::AllowMalePassengers)
		{
			for (int driver = 0; driver < 3; driver++)
				for (int mode = 0; mode < 3; mode++)
					Memory::VP::Patch(Module::exe_ptr<int>(PartnerTable_Addr + ((3 + driver) * 3 + mode) * 4), GirlDriverPartners[driver][mode]);
		}

		return !!hook_orig;
	}

	static AllowCharacterSelection instance;
};
AllowCharacterSelection AllowCharacterSelection::instance;

static uintptr_t am2mUnfoldFcv_Addr = 0;

// am2mUnfoldFcv(fcv@<ebx>, mask@<eax>, work@<edx>) reads one fcurve from the work's
// fcv_cursor when mask is non-zero, else clears its key count
static __declspec(naked) void am2mUnfoldFcv(void* /*fcv*/, int /*mask*/, void* /*work*/)
{
	__asm
	{
		push ebx
		mov  ebx, [esp + 8]
		mov  eax, [esp + 12]
		mov  edx, [esp + 16]
		mov  ecx, am2mUnfoldFcv_Addr
		call ecx
		pop  ebx
		ret
	}
}

// Every in-car driving motion is authored on the male driver skeleton (bone set 3 of
// Common\bone.bin), and the girls' in-car models use bone set 2. UnfoldMdata binds a
// motion's channels to the playing skeleton by bone index alone, so on a girl the male
// channels land on unrelated bones and her limbs get pulled across the car. The two
// sets hold the same joints in a different order, so this rebinds each channel by bone
// name whenever a motion plays on a skeleton other than the one it was authored on.
class FixDriverMotionRetarget : public Hook
{
	// Fields of ST_AM2MWORK, the per character motion state
	static constexpr int Work_BoneSet = 0x8;        // the playing motion's bone set
	static constexpr int Work_BoneCount = 0x10;     // int16, bones in the playing skeleton
	static constexpr int Work_Flags = 0x16;         // uint16, bit 1: channel keys are u16 pairs
	static constexpr int Work_Kdata = 0x18;         // the playing skeleton's kdata array
	static constexpr int Work_ChanKeysWide = 0x38;
	static constexpr int Work_ChanKeysByte = 0x3C;

	// KinematicChain, one per bone, holds the bone's 9 fcurves (AM2Mfcvkey) from 0x48
	static constexpr int Chain_Size = 0x350;
	static constexpr int Chain_Fcv = 0x48;
	static constexpr int Fcv_Size = 0x48;

	// Channel mask bit for each of the 9 fcurves, in the order UnfoldMdata reads them
	static constexpr uint16_t ChannelBits[9] = { 0x20, 0x10, 0x08, 0x04, 0x02, 0x01, 0x100, 0x80, 0x40 };

	// ST_BoneData, one per bone set at the start of bone.bin; kdata records are 0x38 bytes
	// and start with the offset of the bone's name. All offsets are from the file start.
	struct BoneData
	{
		uint16_t unk_0;
		uint16_t bone_count;
		uint32_t unk_4;
		uint32_t kdata_off;
		uint32_t unk_C;
	};
	static constexpr int Kdata_Size = 0x38;
	static constexpr int MaxBoneSets = 32;

	inline static BoneData** bonedata = nullptr;

	// Kdata fields: rest rotation xyz in radians, and the bone's child count
	static constexpr int Kdata_RestRotate = 0x18;
	static constexpr int Kdata_ChildCount = 0x30;
	static constexpr int Kdata_NodeType = 0x04;     // 4 marks an IK effector

	// For each bone of the motion's set: its index in the playing set or -1, and whether
	// its rotation channels are left out. Skinning helpers at the end of a chain can sit
	// on axes turned half a turn from their counterpart (SUNE_R rests at rx = pi on the
	// girls' rig and 0 on the male one), and angles keyed for one rig twist the other's
	// helper around, pulling polygons out of the mesh. Those keep the playing rig's rest
	// rotation, as they do in that rig's own motions.
	struct Remap
	{
		std::vector<int16_t> dst;
		std::vector<uint8_t> keepRestRotation;
	};
	inline static Remap remap[MaxBoneSets][MaxBoneSets];
	inline static bool remapBuilt[MaxBoneSets][MaxBoneSets] = {};

	// The ST_BoneData array ends at an entry with no bones
	static int bone_set_count()
	{
		int limit = int((*bonedata)->kdata_off / sizeof(BoneData));
		int count = 0;
		while (count < limit && count < MaxBoneSets && (*bonedata)[count].bone_count != 0)
			count++;
		return count;
	}

	static const uint8_t* bone_kdata(int set, int bone)
	{
		auto* base = reinterpret_cast<const uint8_t*>(*bonedata);
		return base + (*bonedata)[set].kdata_off + bone * Kdata_Size;
	}

	static const char* bone_name(int set, int bone)
	{
		auto* base = reinterpret_cast<const uint8_t*>(*bonedata);
		return reinterpret_cast<const char*>(base + *reinterpret_cast<const uint32_t*>(bone_kdata(set, bone)));
	}

	static bool rest_axes_differ(int src, int s, int dst, int d)
	{
		if (*reinterpret_cast<const uint32_t*>(bone_kdata(dst, d) + Kdata_ChildCount) != 0)
			return false;

		auto* srcRot = reinterpret_cast<const float*>(bone_kdata(src, s) + Kdata_RestRotate);
		auto* dstRot = reinterpret_cast<const float*>(bone_kdata(dst, d) + Kdata_RestRotate);
		for (int i = 0; i < 3; i++)
			if (fabsf(srcRot[i] - dstRot[i]) > 1.5708f)
				return true;
		return false;
	}

	// The playing skeleton's set, found from the kdata array the work was set up with
	static int skeleton_set(const uint8_t* work)
	{
		auto* kdata = *reinterpret_cast<const uint8_t* const*>(work + Work_Kdata);
		auto* base = reinterpret_cast<const uint8_t*>(*bonedata);
		for (int set = 0; set < bone_set_count(); set++)
			if (base + (*bonedata)[set].kdata_off == kdata)
				return set;
		return -1;
	}

	// Empty when every bone keeps its index, which leaves the motion to the game's own code
	static const Remap& get_remap(int src, int dst)
	{
		auto& map = remap[src][dst];
		if (remapBuilt[src][dst])
			return map;
		remapBuilt[src][dst] = true;

		int srcCount = (*bonedata)[src].bone_count;
		int dstCount = (*bonedata)[dst].bone_count;
		bool identity = srcCount <= dstCount;
		int matched = 0;
		int restKept = 0;

		map.dst.assign(srcCount, -1);
		map.keepRestRotation.assign(srcCount, 0);
		for (int s = 0; s < srcCount; s++)
		{
			const char* name = bone_name(src, s);
			for (int d = 0; d < dstCount; d++)
			{
				if (strcmp(name, bone_name(dst, d)) == 0)
				{
					map.dst[s] = int16_t(d);
					matched++;
					if (rest_axes_differ(src, s, dst, d))
					{
						map.keepRestRotation[s] = 1;
						restKept++;
					}
					break;
				}
			}
			if (map.dst[s] != s)
				identity = false;
		}

		spdlog::info("FixDriverMotionRetarget: bone set {} -> {}, {} of {} bones matched by name, {} kept at rest rotation{}",
			src, dst, matched, srcCount, restKept, identity ? ", same layout" : "");

		if (identity)
		{
			map.dst.clear();
			map.keepRestRotation.clear();
		}
		return map;
	}

	// The male driver rig's unused models (CHR_DR_S00, CHR_DR_W00) model their trousers
	// as thigh stubs, seated and ending under the dash, with no lower legs. Most of each
	// stub is weighted to the hips (kosi), but a few vertices at the knee end are weighted
	// to momo_*_jnt or sune_*_jnt, and their inverse bind matrices are for a standing
	// pose whose knee sits half a metre behind where the stub ends. Once the leg swings
	// forward those vertices rise above the hips and stretch the stub into spikes.
	// Pointing those parts' leg bones at the hips draws each stub as it was modelled.
	static constexpr int16_t BoneKosi = 36;
	static constexpr int16_t LegBones[] = { 39, 40, 46, 47 }; // momo_l_jnt, sune_l_jnt, momo_r_jnt, sune_r_jnt
	static constexpr int MaleDriverChrsets[] = { ChrSet::CHR_DR_W00, ChrSet::CHR_DR_S00 };

	// ST_Rd_chara_tbl: +0x4 int16 count of vertex blend parts, +0xC their array. Each
	// part is 20 bytes: +0x2 int16 bone count, +0x4 int16 bone indices, +0x10 object id.
	static void pin_leg_parts_to_hips(uint8_t* table)
	{
		int partCount = *reinterpret_cast<int16_t*>(table + 0x4);
		auto* parts = *reinterpret_cast<uint8_t**>(table + 0xC);
		if (!parts)
			return;

		int pinned = 0;
		for (int p = 0; p < partCount; p++)
		{
			uint8_t* part = parts + p * 20;
			int boneCount = *reinterpret_cast<int16_t*>(part + 0x2);
			auto* bones = reinterpret_cast<int16_t*>(part + 0x4);
			for (int b = 0; b < boneCount && b < 6; b++)
			{
				for (int16_t leg : LegBones)
				{
					if (bones[b] == leg)
					{
						bones[b] = BoneKosi;
						pinned++;
					}
				}
			}
		}
		if (pinned)
			spdlog::info("FixDriverMotionRetarget: pinned {} leg bone references to the hips", pinned);
	}

	// CHR_DR_S00's hair tips on top of his head (objects 5, 6 and 9, three or four
	// vertices each) each have one vertex weighted fully to the hips or the chest, so the
	// tip stretches into a spike whenever the head turns or leans away from the body.
	// Pointing every bone of those parts at the head keeps each tip on the head.
	static constexpr int16_t BoneKaoJnt = 8;
	static constexpr uint32_t SamHairTipObjects[] = { 5, 6, 9 };

	static void pin_sam_hair_to_head(uint8_t* table)
	{
		int partCount = *reinterpret_cast<int16_t*>(table + 0x4);
		auto* parts = *reinterpret_cast<uint8_t**>(table + 0xC);
		if (!parts)
			return;

		int pinned = 0;
		for (int p = 0; p < partCount; p++)
		{
			uint8_t* part = parts + p * 20;
			// add_offset_chara_tbl has put the xmtset number in the high half
			uint32_t object = *reinterpret_cast<uint32_t*>(part + 0x10) & 0xFFFF;
			if (std::find(std::begin(SamHairTipObjects), std::end(SamHairTipObjects), object) == std::end(SamHairTipObjects))
				continue;

			int boneCount = *reinterpret_cast<int16_t*>(part + 0x2);
			auto* bones = reinterpret_cast<int16_t*>(part + 0x4);
			for (int b = 0; b < boneCount && b < 6; b++)
			{
				if (bones[b] != BoneKaoJnt)
				{
					bones[b] = BoneKaoJnt;
					pinned++;
				}
			}
		}
		if (pinned)
			spdlog::info("FixDriverMotionRetarget: pinned {} hair bone references to the head", pinned);
	}

	inline static uintptr_t* rd_chara_tbl = nullptr;
	inline static SafetyHookInline MakeRobDataTable2_hook = {};
	static void __stdcall MakeRobDataTable2_dest()
	{
		MakeRobDataTable2_hook.stdcall();
		for (int chrset : MaleDriverChrsets)
			if (rd_chara_tbl[chrset])
				pin_leg_parts_to_hips(reinterpret_cast<uint8_t*>(rd_chara_tbl[chrset]));
		if (rd_chara_tbl[ChrSet::CHR_DR_S00])
			pin_sam_hair_to_head(reinterpret_cast<uint8_t*>(rd_chara_tbl[ChrSet::CHR_DR_S00]));
	}

	// A motion's own bone set field is not reliable: the stage event motions are
	// labelled one set below the rig they were built on, and play correctly only because
	// the game ignores the label. The rig a motion fits is found from its keys instead.
	// Motions key position only on the root and on IK effectors, which sit at different
	// indices on each rig, so the rig whose effectors hold the most of the motion's
	// position keys is the one it was made for. Several rigs share a layout, so ties go
	// to the playing rig, then to the motion's label, and a motion with no position keys
	// past the root plays as it is.
	static int detect_motion_set(const uint8_t* mot, const uint8_t* base, int playingSet)
	{
		// ST_MotionData: +0x2 flags (bit 1: u16 key pairs), +0x8 key list size, +0xC its offset
		bool wide = (*reinterpret_cast<const uint16_t*>(mot + 0x2) & 2) != 0;
		uint32_t keysSize = *reinterpret_cast<const uint32_t*>(mot + 0x8);
		const uint8_t* keys = base + *reinterpret_cast<const uint32_t*>(mot + 0xC);

		std::vector<int> moved;
		int pairCount = int(keysSize / (wide ? 4 : 2));
		for (int k = 0; k < pairCount; k++)
		{
			int bone = wide ? reinterpret_cast<const uint16_t*>(keys)[k * 2] : keys[k * 2];
			int mask = wide ? reinterpret_cast<const uint16_t*>(keys)[k * 2 + 1] : keys[k * 2 + 1];
			if (bone > 2 && (mask & 0x38))
				moved.push_back(bone);
		}
		if (moved.empty())
			return playingSet;

		auto score = [&](int set)
		{
			int count = (*bonedata)[set].bone_count;
			int hits = 0;
			for (int bone : moved)
				if (bone < count && *(bone_kdata(set, bone) + Kdata_NodeType) == 4)
					hits++;
			return hits;
		};

		int best = playingSet;
		int bestScore = score(playingSet);

		int labelSet = *reinterpret_cast<const uint16_t*>(mot);
		if (labelSet < bone_set_count() && score(labelSet) > bestScore)
		{
			best = labelSet;
			bestScore = score(labelSet);
		}

		for (int set = 0; set < bone_set_count(); set++)
		{
			int setScore = score(set);
			if (setScore > bestScore)
			{
				best = set;
				bestScore = setScore;
			}
		}
		return best;
	}

	// Set by AM2M_InitMotionData for the UnfoldMdata call it makes
	inline static int pendingMotionSet = -1;

	// The set each motion work's current motion was built for, kept for the wrist fix
	inline static std::unordered_map<const uint8_t*, int> workMotionSet;

	inline static SafetyHookInline AM2M_InitMotionData_hook = {};
	static int __cdecl AM2M_InitMotionData_dest(uint8_t* work, const uint8_t* mot, const uint8_t* base)
	{
		int skelSet = skeleton_set(work);
		pendingMotionSet = skelSet >= 0 ? detect_motion_set(mot, base, skelSet) : -1;
		workMotionSet[work] = pendingMotionSet;
		int ret = AM2M_InitMotionData_hook.ccall<int>(work, mot, base);
		pendingMotionSet = -1;
		return ret;
	}

	// The girls' motions twist the hand about the forearm by 43 degrees typically and
	// up to 87, where the male rig's own motions stay near 13 and 53. Both rigs are bound
	// with a straight wrist, but his wrist skin can't take that much twist and wrings
	// like a broken wrist. When the male rig plays a girls' motion, the hand's twist
	// about the forearm is limited to 30 degrees. Its bend is left as animated: twisting
	// only spins the wrist opening about the arm, but bending tilts it, and a hand bent
	// away from the motion opens a gap between hand and forearm.
	static constexpr int MaleRigSet = 3;
	static constexpr int GirlRigSet = 2;
	static constexpr float WristMaxTwist = 0.5236f;  // 30 degrees

	struct Rot3 { float m[3][3]; };

	static Rot3 rot_mul(const Rot3& a, const Rot3& b)
	{
		Rot3 r{};
		for (int i = 0; i < 3; i++)
			for (int j = 0; j < 3; j++)
				r.m[i][j] = a.m[i][0] * b.m[0][j] + a.m[i][1] * b.m[1][j] + a.m[i][2] * b.m[2][j];
		return r;
	}

	static Rot3 rot_transpose(const Rot3& a)
	{
		Rot3 r{};
		for (int i = 0; i < 3; i++)
			for (int j = 0; j < 3; j++)
				r.m[i][j] = a.m[j][i];
		return r;
	}

	// Row-vector rotation about a unit axis, as D3DXMatrixRotationAxis builds it
	static Rot3 rot_axis(const float k[3], float angle)
	{
		float c = cosf(angle), s = sinf(angle), t = 1 - c;
		Rot3 r{};
		r.m[0][0] = t * k[0] * k[0] + c;        r.m[0][1] = t * k[0] * k[1] + s * k[2]; r.m[0][2] = t * k[0] * k[2] - s * k[1];
		r.m[1][0] = t * k[0] * k[1] - s * k[2]; r.m[1][1] = t * k[1] * k[1] + c;        r.m[1][2] = t * k[1] * k[2] + s * k[0];
		r.m[2][0] = t * k[0] * k[2] + s * k[1]; r.m[2][1] = t * k[1] * k[2] - s * k[0]; r.m[2][2] = t * k[2] * k[2] + c;
		return r;
	}

	// Splits a local rotation into a swing of the X (bone) axis and a twist about it,
	// and limits the twist
	static Rot3 limit_twist(const Rot3& r, float maxTwist)
	{
		const float* x = r.m[0];
		float axis[3] = { 0, -x[2], x[1] };   // (1,0,0) x x
		float s = sqrtf(axis[1] * axis[1] + axis[2] * axis[2]);
		Rot3 sw{ { { 1, 0, 0 }, { 0, 1, 0 }, { 0, 0, 1 } } };
		if (s > 1e-6f)
		{
			axis[1] /= s; axis[2] /= s;
			sw = rot_axis(axis, atan2f(s, x[0]));
		}
		Rot3 tw = rot_mul(r, rot_transpose(sw));
		float twist = std::clamp(atan2f(tw.m[1][2], tw.m[1][1]), -maxTwist, maxTwist);
		const float X[3] = { 1, 0, 0 };
		return rot_mul(rot_axis(X, twist), sw);
	}

	static int find_bone(int set, const char* name)
	{
		for (int b = 0; b < (*bonedata)[set].bone_count; b++)
			if (strcmp(bone_name(set, b), name) == 0)
				return b;
		return -1;
	}

	static void fix_wrists(uint8_t* work)
	{
		auto it = workMotionSet.find(work);
		if (it == workMotionSet.end() || it->second != GirlRigSet || skeleton_set(work) != MaleRigSet)
			return;

		static int bones[2][2] = { { -2 } };   // per side: hand, its parent effector
		if (bones[0][0] == -2)
		{
			const char* hand[2] = { "te_l", "te_r" };
			const char* eff[2] = { "hiji_l_eff", "hiji_r_eff" };
			for (int s = 0; s < 2; s++)
			{
				bones[s][0] = find_bone(MaleRigSet, hand[s]);
				bones[s][1] = find_bone(MaleRigSet, eff[s]);
			}
		}

		uint8_t* chain = *reinterpret_cast<uint8_t**>(work + 0x1C);
		if (!chain)
			return;
		for (int s = 0; s < 2; s++)
		{
			if (bones[s][0] < 0 || bones[s][1] < 0)
				continue;
			auto* handMtx = reinterpret_cast<D3DMATRIX*>(chain + bones[s][0] * Chain_Size);
			auto* effMtx = reinterpret_cast<D3DMATRIX*>(chain + bones[s][1] * Chain_Size);
			Rot3 hand{}, eff{};
			for (int i = 0; i < 3; i++)
				for (int j = 0; j < 3; j++)
				{
					hand.m[i][j] = handMtx->m[i][j];
					eff.m[i][j] = effMtx->m[i][j];
				}
			Rot3 local = limit_twist(rot_mul(hand, rot_transpose(eff)), WristMaxTwist);
			Rot3 world = rot_mul(local, eff);
			for (int i = 0; i < 3; i++)
				for (int j = 0; j < 3; j++)
					handMtx->m[i][j] = world.m[i][j];
		}
	}

	// CHR_DR_S00 and CHR_DR_W00 skin nothing to the hand bones: the forearm ends in a
	// hard edge and the hand is a separate model butted against it, so any wrist angle
	// opens a see-through gap between the two. Their hands are drawn straight along the
	// forearm, using the hand bone's parent (the forearm effector, one bone earlier on
	// the male rig). The hand models are found by their xmtset: W00's and S00's.
	static constexpr uint32_t StraightHandXmtsets[] = { 0x1EB, 0x1EC };

	// ROBDISPWORK::DispHand(RobMotion*, hand bone, hand object) folds the hand bone's
	// matrix into the matrix stack before queueing the draw, so the bone can be put back
	// as soon as it returns
	inline static SafetyHookInline DispHand_hook = {};
	static void __fastcall DispHand_dest(void* dispWork, void* unused, uint8_t* robMotion, int bone, uint32_t objectId)
	{
		uint8_t* work = robMotion + 0x58;
		uint8_t* chain = *reinterpret_cast<uint8_t**>(work + 0x1C);
		int boneCount = *reinterpret_cast<int16_t*>(work + 0x10);
		bool straighten = objectId != 0xFFFFFFFF && chain && bone > 0 && bone < boneCount &&
			std::find(std::begin(StraightHandXmtsets), std::end(StraightHandXmtsets), objectId >> 16) != std::end(StraightHandXmtsets);
		if (!straighten)
		{
			DispHand_hook.thiscall(dispWork, robMotion, bone, objectId);
			return;
		}

		auto* hand = reinterpret_cast<D3DMATRIX*>(chain + bone * Chain_Size);
		auto* forearm = reinterpret_cast<D3DMATRIX*>(chain + (bone - 1) * Chain_Size);
		D3DMATRIX saved = *hand;
		for (int i = 0; i < 3; i++)
			for (int j = 0; j < 3; j++)
				hand->m[i][j] = forearm->m[i][j];
		DispHand_hook.thiscall(dispWork, robMotion, bone, objectId);
		*hand = saved;
	}

	inline static SafetyHookInline RobMotion_Calc_hook = {};
	static int __fastcall RobMotion_Calc_dest(uint8_t* thisptr, int unused)
	{
		int ret = RobMotion_Calc_hook.thiscall<int>(thisptr);
		fix_wrists(thisptr + 0x58);
		return ret;
	}

	inline static SafetyHookInline UnfoldMdata_hook = {};
	static void __cdecl UnfoldMdata_dest(uint8_t* work, uint8_t* chain)
	{
		int motSet = pendingMotionSet;
		int skelSet = skeleton_set(work);
		if (skelSet < 0 || motSet == skelSet || motSet < 0 || motSet >= bone_set_count())
		{
			UnfoldMdata_hook.ccall(work, chain);
			return;
		}

		const auto& map = get_remap(motSet, skelSet);
		if (map.dst.empty())
		{
			UnfoldMdata_hook.ccall(work, chain);
			return;
		}

		// Bones with no counterpart in the motion keep their rest pose
		int dstCount = *reinterpret_cast<int16_t*>(work + Work_BoneCount);
		for (int d = 0; d < dstCount; d++)
			for (int c = 0; c < 9; c++)
				am2mUnfoldFcv(chain + d * Chain_Size + Chain_Fcv + c * Fcv_Size, 0, work);

		// The fcurve stream is stored in the motion's own bone order, so walk the source
		// skeleton in that order. Channels for bones the target lacks are read into a
		// scratch fcurve to keep the stream position right, as are channels left out.
		alignas(4) uint8_t scratch[Fcv_Size];

		bool wide = (*reinterpret_cast<uint16_t*>(work + Work_Flags) & 2) != 0;
		auto* keysWide = *reinterpret_cast<uint16_t**>(work + Work_ChanKeysWide);
		auto* keysByte = *reinterpret_cast<uint8_t**>(work + Work_ChanKeysByte);

		int srcCount = int(map.dst.size());
		for (int s = 0; s < srcCount; s++)
		{
			uint16_t mask = 0;
			if (wide && keysWide[0] == s)
			{
				mask = keysWide[1];
				keysWide += 2;
			}
			else if (!wide && keysByte[0] == s)
			{
				mask = keysByte[1];
				keysByte += 2;
			}
			if (!mask)
				continue;

			int d = map.dst[s];
			for (int c = 0; c < 9; c++)
			{
				if (!(mask & ChannelBits[c]))
					continue;
				bool isRotation = c >= 3 && c <= 5;
				bool keep = d >= 0 && !(isRotation && map.keepRestRotation[s]);
				void* fcv = keep ? chain + d * Chain_Size + Chain_Fcv + c * Fcv_Size : scratch;
				am2mUnfoldFcv(fcv, mask & ChannelBits[c], work);
			}
		}
	}

public:
	std::string_view description() override
	{
		return "FixDriverMotionRetarget";
	}

	bool validate() override
	{
		return Settings::AllowCharacterSelection;
	}

	bool apply() override
	{
		bonedata = Module::exe_ptr<BoneData*>(0x44D974);
		am2mUnfoldFcv_Addr = reinterpret_cast<uintptr_t>(Module::exe_ptr(0x122EE0));

		constexpr int UnfoldMdata_Addr = 0x122F70;
		UnfoldMdata_hook = safetyhook::create_inline(Module::exe_ptr(UnfoldMdata_Addr), UnfoldMdata_dest);

		constexpr int AM2M_InitMotionData_Addr = 0x120750;
		AM2M_InitMotionData_hook = safetyhook::create_inline(Module::exe_ptr(AM2M_InitMotionData_Addr), AM2M_InitMotionData_dest);

		rd_chara_tbl = Module::exe_ptr<uintptr_t>(0x42F388);
		constexpr int MakeRobDataTable2_Addr = 0x88B80;
		MakeRobDataTable2_hook = safetyhook::create_inline(Module::exe_ptr(MakeRobDataTable2_Addr), MakeRobDataTable2_dest);

		constexpr int RobMotion_Calc_Addr = 0xF2520;
		RobMotion_Calc_hook = safetyhook::create_inline(Module::exe_ptr(RobMotion_Calc_Addr), RobMotion_Calc_dest);

		constexpr int DispHand_Addr = 0x113E40;
		DispHand_hook = safetyhook::create_inline(Module::exe_ptr(DispHand_Addr), DispHand_dest);

		return UnfoldMdata_hook && AM2M_InitMotionData_hook;
	}

	static FixDriverMotionRetarget instance;
};
FixDriverMotionRetarget FixDriverMotionRetarget::instance;

// A guy riding as passenger plays the girls' passenger motions. Many of those only suit
// a girl: clasping her hands or gazing at the driver, makeup, hands at her mouth or
// beside her head when scared, and hitting, choking or scolding the driver. When a
// motion goes to a character on the male rig (bone set 3 of Common\bone.bin), those
// motion ids are swapped for ones the passenger already has that suit a guy. Ids are
// (motion file group << 16) | index in group, as listed in Common\motdata_table.bin.
class MalePassengerMotions : public Hook
{
	struct Swap
	{
		int from;
		int to;
	};

	static constexpr int SUWARI_LP = 0x6004B;      // sitting
	static constexpr int HOOZUE_01 = 0x60055;      // leaning on the door, head on hand
	static constexpr int YUBISASI_01 = 0x60047;    // pointing out of the window
	static constexpr int NUKARERU_02 = 0x60025;    // shaking a fist out of the window
	static constexpr int NUKARERU_03 = 0x60026;    // arms out, palms open: "what was that?"
	static constexpr int BUTUKARU_03 = 0x60060;    // bracing a hand on the dash
	static constexpr int DORIFUTO_03 = 0x60070;    // one arm waving overhead
	static constexpr int DORIFUTO_LP = 0x60049;    // one arm waving overhead, loop
	static constexpr int OCVT_11 = 0x22000E;       // waving out of the window
	static constexpr int AA02 = 0x230004;          // hand to head, "ouch"

	// The male driver's own goal celebration, a fist pumped up and forward. It plays on
	// his own rig with no retargeting. The girls' fist pump raises the arm straight up
	// over the head, a pose the male mesh dents at the shoulder in.
	static constexpr int GOOL_01 = 0x60057;
	static constexpr int GOOL_01_ST = 0x60042;
	static constexpr int GOOL_01_LP = 0x6004F;
	static constexpr int GOOL_01_EN = 0x6005D;

	// Starting poses, set with RobMotion::SetMotion by RobHeroine_Init and looped until
	// the race is under way. FA05 also plays as an idle action, which Swaps covers.
	static constexpr Swap StartSwaps[] = {
		{ 0x25000C, GOOL_01_LP },  // FA05, hands clasped gazing at the driver
		{ 0x260012, GOOL_01_LP },  // FB61, ends with hands clasped at her chest (Heart Attack)
	};

	static constexpr Swap Swaps[] = {
		// Idle actions and route fork reactions
		{ 0x25000C, HOOZUE_01 },   // FA05, hands clasped gazing at the driver
		{ 0x250004, YUBISASI_01 }, // FA02, hands clasped at chest
		{ 0x260005, YUBISASI_01 }, // FB01, hands clasped at chest
		{ 0x60037, OCVT_11 },      // KESHOU_01, makeup

		// Racing reactions
		{ 0x60024, NUKARERU_02 },  // NUKARERU_01, hands at her mouth when overtaken
		{ 0x6006E, DORIFUTO_03 },  // DORIFUTO_02, hands beside her head when cornering
		{ 0x6006B, DORIFUTO_03 },  // DORIFUTO_01, the same
		{ 0x60071, DORIFUTO_LP },  // DORIFUTO_02_LP, the same, looped at the online goal
		{ 0x60061, SUWARI_LP },    // DORIFUTO_02_ST
		{ 0x60009, SUWARI_LP },    // DORIFUTO_02_EN
		{ 0x60039, SUWARI_LP },    // DORIFUTO_ST
		{ 0x60052, SUWARI_LP },    // DORIFUTO_EN
		{ 0x230003, AA02 },        // AA01, hand on her heart after a bump
		{ 0x240000, AA02 },        // AB01, leaning onto the driver after a bump
		{ 0x230000, BUTUKARU_03 }, // AA03, hands beside her head after a crash

		// Two fists up by the shoulders, clasped hands gazing at the driver at the Heart
		// Attack goal, and the girls' own fist pump (time extends, Heart Attack goals)
		// become his goal celebration
		{ 0x250003, GOOL_01 },     // FA01
		{ 0x25000B, GOOL_01_ST },
		{ 0x250006, GOOL_01_LP },
		{ 0x250005, GOOL_01_EN },
		{ 0x260009, GOOL_01 },     // FB05
		{ 0x260002, GOOL_01_ST },
		{ 0x26000B, GOOL_01_LP },
		{ 0x260000, GOOL_01_EN },
		{ 0x26000D, GOOL_01 },     // FB08
		{ 0x26000A, GOOL_01_ST },
		{ 0x260013, GOOL_01_LP },
		{ 0x260006, GOOL_01_EN },

		// Hitting or scolding the driver. The _LP loops play at game over, on the online
		// results screen and, for OCVT_05_LP, while a car state flag in unk_248 is set.
		{ 0x6006C, NUKARERU_03 },  // SPIN_POKAPOKA_01, pummelling
		{ 0x6002F, SUWARI_LP },
		{ 0x60036, NUKARERU_03 },
		{ 0x60045, SUWARI_LP },
		{ 0x60022, NUKARERU_03 },  // SPIN_NAGURI_01, punching
		{ 0x6000A, SUWARI_LP },
		{ 0x6001A, NUKARERU_03 },
		{ 0x60029, SUWARI_LP },
		{ 0x6006D, NUKARERU_03 },  // SPIN_KUBISIME_01, choking
		{ 0x60073, SUWARI_LP },
		{ 0x60006, NUKARERU_03 },
		{ 0x60019, SUWARI_LP },
		{ 0x60034, NUKARERU_03 },  // SPIN_HATAKU_01, slapping
		{ 0x60040, SUWARI_LP },
		{ 0x6004E, NUKARERU_03 },
		{ 0x6005B, SUWARI_LP },
		{ 0x60048, AA02 },         // SPIN_YUBISASI_01, leaning over scolding
		{ 0x60004, SUWARI_LP },
		{ 0x60012, NUKARERU_03 },
		{ 0x60020, SUWARI_LP },
		{ 0x22000F, NUKARERU_03 }, // OCVT_05, flailing at the driver
		{ 0x22000A, SUWARI_LP },
		{ 0x220007, NUKARERU_03 },
		{ 0x220006, SUWARI_LP },
	};

	static constexpr int MaleRigBoneSet = 3;
	static constexpr int RobMotion_BoneData = 0x54;  // ST_BoneData* the character's skeleton was built from
	static constexpr int BoneDataSize = 0x10;

	inline static uint8_t** bonedata = nullptr;      // Common\bone.bin, ST_BoneData array at its start
	inline static void** mot_data = nullptr;         // loaded motion file for each group, or null

	template <size_t N>
	static int swap_motion(uint8_t* robMotion, int id, const Swap (&swaps)[N])
	{
		auto* bone = *reinterpret_cast<uint8_t**>(robMotion + RobMotion_BoneData);
		if (!bone || bone != *bonedata + MaleRigBoneSet * BoneDataSize)
			return id;

		// SetMotionConnect reads the group's motion file without checking it is loaded,
		// so a swap into a group this mode hasn't loaded sits still instead
		for (const Swap& swap : swaps)
		{
			if (swap.from != id)
				continue;
			if (mot_data[swap.to >> 16])
				return swap.to;
			return mot_data[SUWARI_LP >> 16] ? SUWARI_LP : id;
		}
		return id;
	}

	// SetMotionConnect calls SetMotion itself when it blends over less than one frame,
	// by which point its own swap has already been made
	inline static SafetyHookInline SetMotion_hook = {};
	static int __fastcall SetMotion_dest(uint8_t* thisptr, int unused, int id)
	{
		id = swap_motion(thisptr, id, StartSwaps);
		return SetMotion_hook.thiscall<int>(thisptr, swap_motion(thisptr, id, Swaps));
	}

	inline static SafetyHookInline SetMotionConnect_hook = {};
	static int __fastcall SetMotionConnect_dest(uint8_t* thisptr, int unused, int id, float frame, float blendFrames)
	{
		return SetMotionConnect_hook.thiscall<int>(thisptr, swap_motion(thisptr, id, Swaps), frame, blendFrames);
	}

public:
	std::string_view description() override
	{
		return "MalePassengerMotions";
	}

	bool validate() override
	{
		return Settings::AllowCharacterSelection && Settings::AllowMalePassengers;
	}

	bool apply() override
	{
		bonedata = Module::exe_ptr<uint8_t*>(0x44D974);
		mot_data = Module::exe_ptr<void*>(0x44DD68);

		constexpr int RobMotion_SetMotion_Addr = 0xF2280;
		constexpr int RobMotion_SetMotionConnect_Addr = 0xF2320;
		SetMotion_hook = safetyhook::create_inline(Module::exe_ptr(RobMotion_SetMotion_Addr), SetMotion_dest);
		SetMotionConnect_hook = safetyhook::create_inline(Module::exe_ptr(RobMotion_SetMotionConnect_Addr), SetMotionConnect_dest);

		return SetMotion_hook && SetMotionConnect_hook;
	}

	static MalePassengerMotions instance;
};
MalePassengerMotions MalePassengerMotions::instance;

// Network debugging: running several copies on one PC and tracing join traffic
#ifdef _DEBUG
class AllowMultipleInstances : public Hook
{
public:
	std::string_view description() override
	{
		return "AllowMultipleInstances";
	}

	bool validate() override
	{
		return Settings::AllowMultipleInstances;
	}

	void declare_settings() override
	{
		Settings::AllowMultipleInstances.needs_restart();
	}

	bool apply() override
	{
		// WinMain quits when its named mutex already exists (ERROR_ALREADY_EXISTS),
		// this makes that jnz unconditional
		constexpr int WinMain_MutexExistsCheck_Addr = 0x180BD;
		Memory::VP::Patch(Module::exe_ptr(WinMain_MutexExistsCheck_Addr), { uint8_t(0xEB) });
		return true;
	}

	static AllowMultipleInstances instance;
};
AllowMultipleInstances AllowMultipleInstances::instance;

// The game binds a game socket on 41455 and a broadcast socket on 41456, and also
// records 41455 as its own port in the local peer it sets up for hosting. A copy
// using another port has to record that one too, or a reply from a host on the same
// PC matches the local peer first and gets dropped as its own packet.
//
// LAN discovery broadcasts to 41456, and unmodified players always join on 41455.
class NetworkPort : public Hook
{
	static constexpr int SocketInit_BroadcastPort_Addr = 0x91A05;
	static constexpr int SocketInit_GamePort_Addr = 0x91A16;
	static constexpr int CreateServer_LocalPortOnline_Addr = 0x54EDE;
	static constexpr int CreateServer_LocalPortLan_Addr = 0x54F5A;

public:
	std::string_view description() override
	{
		return "NetworkPort";
	}

	bool validate() override
	{
		return Settings::NetworkPort != 41455;
	}

	void declare_settings() override
	{
		Settings::NetworkPort.needs_restart();
	}

	bool apply() override
	{
		const uint32_t port = uint32_t(Settings::NetworkPort.get());

		Memory::VP::Patch(Module::exe_ptr<uint32_t>(SocketInit_GamePort_Addr), port);
		Memory::VP::Patch(Module::exe_ptr<uint32_t>(SocketInit_BroadcastPort_Addr), port + 1);
		Memory::VP::Patch(Module::exe_ptr<uint32_t>(CreateServer_LocalPortOnline_Addr), port);
		Memory::VP::Patch(Module::exe_ptr<uint32_t>(CreateServer_LocalPortLan_Addr), port);

		spdlog::info("NetworkPort: binding {} and {}", port, port + 1);
		return true;
	}

	static NetworkPort instance;
};
NetworkPort NetworkPort::instance;

// Connecting to a host on whatever port it actually listens on.
//
// A host announces its real address, and the game throws the port away twice
// over. On a LAN the 0x1B reply carries the host's whole address, and the
// browser keeps only the address the reply arrived from. Online the list is
// built from a bdAddr, which carries a port, and only the address is read out.
// All four places that later decide where to connect then write 41455 back in.
//
// That is why a host has to be reachable on exactly 41455, so port forwarding
// has to name that one port and two people behind one router cannot both host.
//
// Ports are remembered against the host's address rather than its position in
// the list, because the three join paths find their host differently: the LAN
// browser has a list index, the online list has its own, and the third resolves
// a bdString. All three end up writing the same pair of globals, so correcting
// those after the fact covers every one.
//
// Nothing changes against an unmodified host: it announces 41455, so that is
// what gets remembered and used.
namespace HostPort
{
	constexpr uint16_t Default = 41455;

	// The LAN browser holds 25 entries and the online list reuses the same
	// array, so this only has to outlast one browse.
	constexpr int Slots = 32;

	struct Entry
	{
		uint32_t ip;
		uint16_t port;
	};
	static Entry Known[Slots] = {};
	static int Next = 0;

	// Only a port that is new or has changed is worth a line: a browse repeats
	// the same replies for as long as it is open. Naming where it came from
	// separates a LAN reply that was never parsed from an online list entry that
	// never carried a port.
	static void Remember(uint32_t ip, uint16_t port, const char* source)
	{
		if (!ip)
			return;

		for (Entry& e : Known)
		{
			if (e.ip == ip)
			{
				if (e.port != port)
					spdlog::info("NetworkAdvertisedPort: {}.{}.{}.{} moved to port {} from {} ({})",
						ip & 0xFF, (ip >> 8) & 0xFF, (ip >> 16) & 0xFF, ip >> 24,
						port, e.port, source);

				e.port = port;
				return;
			}
		}

		if (port != Default)
			spdlog::info("NetworkAdvertisedPort: {}.{}.{}.{} announced port {} ({})",
				ip & 0xFF, (ip >> 8) & 0xFF, (ip >> 16) & 0xFF, ip >> 24, port, source);

		Known[Next] = { ip, port };
		Next = (Next + 1) % Slots;
	}

	static uint16_t Lookup(uint32_t ip)
	{
		for (const Entry& e : Known)
			if (e.ip == ip && e.port)
				return e.port;

		return Default;
	}
};

class NetworkAdvertisedPort : public Hook
{
	static uint32_t* HostIp()   { return Module::exe_ptr<uint32_t>(GameAddr::g_JoinHostIp); }
	static uint32_t* HostPort() { return Module::exe_ptr<uint32_t>(GameAddr::g_JoinHostPort); }

	// Whatever the join path just decided, point it at the port that host said
	// it was listening on.
	static void CorrectChosenHost()
	{
		const uint16_t port = HostPort::Lookup(*HostIp());
		if (*HostPort() != port)
		{
			spdlog::info("NetworkAdvertisedPort: host {:#x} is on port {}, not {}",
				*HostIp(), port, *HostPort());
			*HostPort() = port;
		}
	}

	// The online list is built from a bdCommonAddr that carries the announced
	// port, and only the address is ever read out of it. Catch it in passing,
	// then pair it with whatever address the entry ends up holding.
	inline static uint16_t PendingPort = 0;

	static void AddEntry_PublicAddr_dest(SafetyHookContext& ctx)
	{
		PendingPort = 0;
		if (ctx.ecx)
			PendingPort = *reinterpret_cast<uint16_t*>(ctx.ecx + GameAddr::BdCommonAddr_PublicPort);
	}

	inline static SafetyHookMid AddEntry_PublicAddr_hook = {};
	inline static SafetyHookInline AddEntry_hook = {};

	static char __fastcall AddEntry_dest(char* self, void* unused)
	{
		uint32_t* count = Module::exe_ptr<uint32_t>(GameAddr::g_ServerListCount);
		const uint32_t before = *count;

		PendingPort = 0;
		const char result = AddEntry_hook.thiscall<char>(self);

		// Read the address back out of the entry itself, so the key always
		// matches the one the join paths will look up.
		if (PendingPort && *count > before)
		{
			const uint8_t* entry = Module::exe_ptr<uint8_t>(GameAddr::g_ServerList)
				+ GameAddr::ServerListStride * (*count - 1);
			uint32_t ip = 0;
			std::memcpy(&ip, entry + GameAddr::ServerListAddrOffset, sizeof(ip));
			HostPort::Remember(ip, PendingPort, "server list");
		}

		return result;
	}

	// Network_SendTo sends to a peer behind the same public address on its LAN address,
	// at port 41455 rather than the port recorded for it. Two copies on one PC share
	// every address, so a host replying to the other copy sends to itself. For a peer on
	// this same machine its recorded port is used instead; peers on other machines
	// behind the same router keep 41455, as the port recorded for them can be the
	// router's mapping.
	static constexpr int Network_SendTo_PushLanPort_Call = 0x91BD7; // call htons, 41455 pushed, edi = destination

	inline static SafetyHookMid SendToLanPort_hook = {};
	static void SendToLanPort_dest(SafetyHookContext& ctx)
	{
		auto* dest = reinterpret_cast<NetworkSockAddr*>(ctx.edi);
		auto* pushedPort = reinterpret_cast<uint32_t*>(ctx.esp);
		if (!dest || *pushedPort != HostPort::Default || !dest->lan_ip_8 || !dest->port_4 || dest->port_4 == HostPort::Default)
			return;

		SumoNet_NetDriver* driver = *Game::SumoNet_CurNetDriver;
		SumoNet_Peer* localPeer = driver ? driver->local_peer_58 : nullptr;
		if (localPeer && localPeer->addr_244.lan_ip_8 == dest->lan_ip_8)
		{
			static int logged = 0;
			if (logged++ < 4)
				spdlog::info("NetworkAdvertisedPort: peer on this PC, sending to port {} instead of 41455", dest->port_4);
			*pushedPort = dest->port_4;
		}
	}

	inline static SafetyHookInline RecvFrom_hook = {};
	inline static SafetyHookInline BrowseSelect_hook = {};
	inline static SafetyHookInline JoinByAddress_hook = {};
	inline static SafetyHookInline ListSelect_hook = {};
	inline static SafetyHookInline SockAddrInit_hook = {};

	// A LAN reply carries [len][0x1B][u32 ip][u16 port][u32 lan ip]..., and the
	// browser files it under the address it arrived from, so remember the port
	// under the same one.
	static char __fastcall RecvFrom_dest(cNetworkRecv* self, void* unused, int socketIndex,
		NetworkSockAddr* from, int a4)
	{
		const char got = RecvFrom_hook.thiscall<char>(self, socketIndex, from, a4);

		if (got && from && self && self->data_0 && self->length_4 >= 9 && self->data_0[2] == 0x1B)
		{
			uint16_t advertised = 0;
			std::memcpy(&advertised, &self->data_0[7], sizeof(advertised));
			if (advertised)
				HostPort::Remember(from->ip_addr_0, advertised, "LAN reply");
		}

		return got;
	}

	static int __stdcall BrowseSelect_dest(int index, int a2)
	{
		const int result = BrowseSelect_hook.stdcall<int>(index, a2);
		CorrectChosenHost();

		return result;
	}

	static void __fastcall JoinByAddress_dest(int self, void* unused)
	{
		JoinByAddress_hook.thiscall<void>(self);
		CorrectChosenHost();
	}

	static void __fastcall ListSelect_dest(uint32_t* self, void* unused)
	{
		ListSelect_hook.thiscall<void>(self);
		CorrectChosenHost();
	}

	// The reachability probe builds its destination straight from an entry's
	// address field rather than the globals above, so catch that one by the
	// pointer it is handed. Restricting it to pointers inside the list keeps
	// every other caller of this untouched.
	static char __fastcall SockAddrInit_dest(NetworkSockAddr* self, void* unused,
		uint32_t* addr, int16_t port, int16_t nodeId, uint32_t* lanIp)
	{
		if (port == int16_t(HostPort::Default) && addr)
		{
			const uintptr_t base = uintptr_t(Module::exe_ptr<uint8_t>(GameAddr::g_ServerList))
				+ GameAddr::ServerListAddrOffset;
			const uintptr_t here = uintptr_t(addr);

			if (here >= base && here < base + GameAddr::ServerListSlots * GameAddr::ServerListStride &&
				((here - base) % GameAddr::ServerListStride) == 0)
			{
				port = int16_t(HostPort::Lookup(*addr));
			}
		}

		return SockAddrInit_hook.thiscall<char>(self, addr, port, nodeId, lanIp);
	}

public:
	std::string_view description() override
	{
		return "NetworkAdvertisedPort";
	}

	bool validate() override
	{
		return Settings::NetworkUseAdvertisedPort;
	}

	void declare_settings() override
	{
		Settings::NetworkUseAdvertisedPort.needs_restart();
	}

	bool apply() override
	{
		RecvFrom_hook = safetyhook::create_inline(
			Module::exe_ptr(GameAddr::Network_RecvFrom), RecvFrom_dest);
		BrowseSelect_hook = safetyhook::create_inline(
			Module::exe_ptr(GameAddr::Sumo_JoinFromBrowseList), BrowseSelect_dest);
		JoinByAddress_hook = safetyhook::create_inline(
			Module::exe_ptr(GameAddr::Sumo_JoinByAddress), JoinByAddress_dest);
		ListSelect_hook = safetyhook::create_inline(
			Module::exe_ptr(GameAddr::Sumo_JoinFromServerList), ListSelect_dest);
		SockAddrInit_hook = safetyhook::create_inline(
			Module::exe_ptr(GameAddr::NetworkSockAddr_Init), SockAddrInit_dest);
		AddEntry_hook = safetyhook::create_inline(
			Module::exe_ptr(GameAddr::Sumo_AddServerListEntry), AddEntry_dest);
		AddEntry_PublicAddr_hook = safetyhook::create_mid(
			Module::exe_ptr(GameAddr::Sumo_AddServerListEntry_PublicAddr), AddEntry_PublicAddr_dest);
		SendToLanPort_hook = safetyhook::create_mid(
			Module::exe_ptr(Network_SendTo_PushLanPort_Call), SendToLanPort_dest);

		return !!RecvFrom_hook && !!BrowseSelect_hook && !!JoinByAddress_hook
			&& !!ListSelect_hook && !!SockAddrInit_hook && !!AddEntry_hook
			&& !!AddEntry_PublicAddr_hook;
	}

	static NetworkAdvertisedPort instance;
};
NetworkAdvertisedPort NetworkAdvertisedPort::instance;

// Tracing, for working out where join traffic actually goes.
//
// Logs the four points that decide whether a join completes: which ports got
// bound, where each datagram is addressed, whether an arriving datagram is
// recognised as an existing peer, and every peer allocation. A client that is
// never recognised gets a fresh peer per retry, which is what filling every
// lobby slot from one connection looks like.
class NetworkTraceLog : public Hook
{
	static std::string Addr(const NetworkSockAddr& a)
	{
		const uint32_t ip = a.ip_addr_0;
		return fmt::format("{}.{}.{}.{}:{} (node {:#06x})",
			ip & 0xFF, (ip >> 8) & 0xFF, (ip >> 16) & 0xFF, (ip >> 24) & 0xFF,
			a.port_4, a.node_id_6);
	}

	// A datagram carries several messages and a length table written backwards
	// from its tail, so the opcode byte alone describes only the first of them.
	// The leading bytes are enough to unpick the rest by hand afterwards.
	static std::string Hex(const uint8_t* data, int len)
	{
		constexpr int Most = 12;

		std::string out;
		for (int i = 0; i < len && i < Most; i++)
			out += fmt::format("{}{:02x}", i ? " " : "", data[i]);

		if (len > Most)
			out += " ...";

		return out;
	}

	inline static SafetyHookInline SocketInit_hook = {};
	inline static SafetyHookInline SendTo_hook = {};
	inline static SafetyHookInline FindPeerByAddr_hook = {};
	inline static SafetyHookInline AllocPeer_hook = {};

	static int __cdecl SocketInit_dest(int isBroadcastSocket)
	{
		const int existing = SocketInit_hook.ccall<int>(isBroadcastSocket);

		// Only interesting the first time each socket is created; afterwards
		// this returns the cached handle every send and receive.
		static int reported[2] = { -1, -1 };
		const int slot = isBroadcastSocket ? 1 : 0;
		if (existing != -1 && reported[slot] != existing)
		{
			reported[slot] = existing;
			spdlog::info("[net] socket {} opened, handle {}", slot, existing);
		}

		return existing;
	}

	static bool __fastcall SendTo_dest(cNetworkSend* self, void* unused, NetworkSockAddr* dest, char broadcast, int a4)
	{
		const uint8_t op = (self && self->data_4 && self->send_len_8 > 2) ? self->data_4[2] : 0xFF;

		const bool sent = SendTo_hook.thiscall<bool>(self, dest, broadcast, a4);

		// A false result means sendto wrote fewer bytes than asked, or failed
		// outright, which is the difference between a packet that never arrived
		// and one that was never really sent.
		const std::string bytes = (self && self->data_4) ? Hex(self->data_4, self->send_len_8) : "";

		if (dest)
			spdlog::info("[net] send op {:#04x} len {} -> {}  [{}]{}", op, self->send_len_8,
				Addr(*dest), bytes,
				sent ? "" : fmt::format("  FAILED (err {})", GetLastError()));
		else
			spdlog::info("[net] send op {:#04x} len {} -> broadcast  [{}]{}", op, self->send_len_8,
				bytes, sent ? "" : fmt::format("  FAILED (err {})", GetLastError()));

		return sent;
	}

	inline static SafetyHookInline RecvFrom_hook = {};
	inline static SafetyHookInline RecvPump_hook = {};
	inline static SafetyHookInline HandlePacket_hook = {};

	static char __fastcall RecvFrom_dest(cNetworkRecv* self, void* unused, int socketIndex,
		NetworkSockAddr* from, int a4)
	{
		const char got = RecvFrom_hook.thiscall<char>(self, socketIndex, from, a4);

		// Called every frame whether anything arrived or not.
		if (got && self && self->data_0)
			spdlog::info("[net] recv op {:#04x} len {} on socket {} <- {}  [{}]",
				self->length_4 > 2 ? self->data_0[2] : 0xFF, self->length_4,
				socketIndex ? 1 : 0, from ? Addr(*from) : "?",
				Hex(self->data_0, self->length_4));

		return got;
	}

	static int __fastcall RecvPump_dest(void* self, void* unused, int discard)
	{
		// Non-zero drains the socket and throws everything away, so nothing
		// received while it is set will ever reach a handler.
		static int lastMode = -1;
		if (discard != lastMode)
		{
			lastMode = discard;
			spdlog::warn("[net] receive pump now {}", discard ? "DISCARDING" : "dispatching");
		}

		return RecvPump_hook.thiscall<int>(self, discard);
	}

	// Ends in "retn 8", so it clears its own arguments despite being listed as
	// cdecl. A cdecl replacement leaves them behind and unwinds the caller onto
	// the wrong return address.
	static int __stdcall HandlePacket_dest(cNetworkRecv* recv, SumoNet_Peer* peer)
	{
		const int result = HandlePacket_hook.stdcall<int>(recv, peer);

		spdlog::info("[net] dispatch op {:#04x} peer {} -> {}",
			(recv && recv->data_0 && recv->length_4 > 2) ? recv->data_0[2] : 0xFF,
			peer ? "known" : "none", result ? "handled" : "REJECTED");

		return result;
	}

	inline static SafetyHookInline DispatchClient_hook = {};
	inline static SafetyHookInline DispatchHost_hook = {};

	// SumoNet_HandlePacket is reached once per datagram and loops over the
	// messages inside it, so these are the only places every message is visible
	// one at a time. Which of the two runs also says whether this copy took the
	// datagram as a host or as a client, which is not otherwise in the log.
	static char __cdecl DispatchClient_dest(int opcode, cNetworkRecv* msg)
	{
		const char result = DispatchClient_hook.ccall<char>(opcode, msg);

		spdlog::info("[net] client op {:#04x} len {} -> {}", opcode,
			msg ? msg->length_4 : -1, result ? "handled" : "REJECTED");

		return result;
	}

	static char __cdecl DispatchHost_dest(int opcode, cNetworkRecv* msg, SumoNet_Peer* peer, int fromAddr)
	{
		const char result = DispatchHost_hook.ccall<char>(opcode, msg, peer, fromAddr);

		spdlog::info("[net] host op {:#04x} len {} from node {:#06x} -> {}", opcode,
			msg ? msg->length_4 : -1, peer ? peer->node_id_0 : 0xFFFF,
			result ? "handled" : "REJECTED");

		return result;
	}

	static SumoNet_Peer* __fastcall FindPeerByAddr_dest(SumoNet_NetDriver* driver, void* unused, NetworkSockAddr* from)
	{
		SumoNet_Peer* found = FindPeerByAddr_hook.thiscall<SumoNet_Peer*>(driver, from);

		if (!found && from)
		{
			// Every miss here on a datagram that is not a first contact means
			// another peer is about to be allocated for a node already known.
			spdlog::warn("[net] no peer for {} ({} known)", Addr(*from),
				driver ? driver->peer_count_14 : -1);

			for (int i = 0; driver && i < driver->peer_count_14; i++)
				if (driver->peers_18[i])
					spdlog::warn("[net]   known peer {} at {}", i, Addr(driver->peers_18[i]->addr_244));
		}

		return found;
	}

	static SumoNet_Peer* __fastcall AllocPeer_dest(SumoNet_NetDriver* driver, void* unused)
	{
		SumoNet_Peer* peer = AllocPeer_hook.thiscall<SumoNet_Peer*>(driver);

		spdlog::warn("[net] allocated peer {:p}, now {} peers", fmt::ptr(peer),
			driver ? driver->peer_count_14 : -1);

		return peer;
	}

public:
	std::string_view description() override
	{
		return "NetworkTraceLog";
	}

	bool validate() override
	{
		return Settings::NetworkTraceLog;
	}

	void declare_settings() override
	{
		Settings::NetworkTraceLog.needs_restart();
	}

	bool apply() override
	{
		SocketInit_hook = safetyhook::create_inline(
			Module::exe_ptr(GameAddr::Network_SocketInit), SocketInit_dest);
		SendTo_hook = safetyhook::create_inline(
			Module::exe_ptr(GameAddr::Network_SendTo), SendTo_dest);
		FindPeerByAddr_hook = safetyhook::create_inline(
			Module::exe_ptr(GameAddr::SumoNet_FindPeerByAddr), FindPeerByAddr_dest);
		AllocPeer_hook = safetyhook::create_inline(
			Module::exe_ptr(GameAddr::SumoNet_AllocPeer), AllocPeer_dest);
		RecvFrom_hook = safetyhook::create_inline(
			Module::exe_ptr(GameAddr::Network_RecvFrom), RecvFrom_dest);
		RecvPump_hook = safetyhook::create_inline(
			Module::exe_ptr(GameAddr::Network_RecvPort41455), RecvPump_dest);
		HandlePacket_hook = safetyhook::create_inline(
			Module::exe_ptr(GameAddr::SumoNet_HandlePacket), HandlePacket_dest);
		DispatchClient_hook = safetyhook::create_inline(
			Module::exe_ptr(GameAddr::SumoNet_DispatchClientOpcode), DispatchClient_dest);
		DispatchHost_hook = safetyhook::create_inline(
			Module::exe_ptr(GameAddr::SumoNet_DispatchHostOpcode), DispatchHost_dest);

		return !!SocketInit_hook && !!SendTo_hook && !!FindPeerByAddr_hook && !!AllocPeer_hook
			&& !!RecvFrom_hook && !!RecvPump_hook && !!HandlePacket_hook
			&& !!DispatchClient_hook && !!DispatchHost_hook;
	}

	static NetworkTraceLog instance;
};
NetworkTraceLog NetworkTraceLog::instance;

// The address the game tells other players to reach it on.
//
// Network_GetInterfaceIP walks the machine's addresses and takes the first that
// is not 10.x, not 192.168.x and not 127.x, preferring a public address over a
// LAN one. An adapter that never got a DHCP lease sits on 169.254.x.x, which
// none of those tests exclude, so it gets chosen ahead of the real LAN address.
//
// Everyone then receives an address that routes nowhere. Discovery still works,
// because replies to a broadcast go back to the address the probe arrived from,
// but joining does not: the host stores the advertised address, answers into
// nothing, and fails to recognise the client's next attempt, so it allocates a
// fresh peer per retry until the lobby is full of dead entries.
//
// Same order of preference, with link-local and loopback excluded from both
// passes. NetworkLocalIP overrides the choice outright.
class NetworkLocalAddress : public Hook
{
	static bool IsLoopback(uint32_t ip) { return (ip & 0xFF) == 127; }
	static bool IsLinkLocal(uint32_t ip) { return (ip & 0xFFFF) == 0xFEA9; }   // 169.254
	static bool IsPrivate(uint32_t ip)
	{
		return (ip & 0xFF) == 10                       // 10.0.0.0/8
			|| (ip & 0xFFFF) == 0xA8C0                 // 192.168.0.0/16
			|| ((ip & 0xFF) == 172 && ((ip >> 8) & 0xF0) == 16); // 172.16.0.0/12
	}

	static bool IsUsable(uint32_t ip)
	{
		return ip != 0 && !IsLoopback(ip) && !IsLinkLocal(ip);
	}

	// Addresses are held with the first octet in the low byte, matching the
	// order they arrive in from the interface list.
	static bool ParseDottedQuad(const std::string& text, uint32_t& out)
	{
		uint32_t octets[4] = {};
		int octet = 0;
		int digits = 0;

		for (char c : text)
		{
			if (c >= '0' && c <= '9')
			{
				octets[octet] = (octets[octet] * 10) + uint32_t(c - '0');
				if (octets[octet] > 255 || ++digits > 3)
					return false;
			}
			else if (c == '.')
			{
				if (!digits || ++octet > 3)
					return false;
				digits = 0;
			}
			else
			{
				return false;
			}
		}

		if (octet != 3 || !digits)
			return false;

		out = octets[0] | (octets[1] << 8) | (octets[2] << 16) | (octets[3] << 24);
		return true;
	}

	static std::string Dotted(uint32_t ip)
	{
		return fmt::format("{}.{}.{}.{}", ip & 0xFF, (ip >> 8) & 0xFF, (ip >> 16) & 0xFF, ip >> 24);
	}

	// Runs once when networking starts, and again if it is torn down and brought
	// back up, so only a change is worth a line. Which address it settles on
	// decides whether anyone can join at all, and a machine with a VPN, a
	// virtual adapter or a stale DHCP lease has several to choose between.
	static uint32_t Chose(uint32_t ip, const char* why)
	{
		static uint32_t reported = 0;
		if (ip != reported)
		{
			reported = ip;
			spdlog::info("NetworkLocalAddress: telling other players to use {} ({})",
				Dotted(ip), why);
		}

		return ip;
	}

	inline static SafetyHookInline GetInterfaceIP_hook = {};

	static uint32_t __fastcall GetInterfaceIP_dest(int* count, void* unused)
	{
		const std::string& forcedText = Settings::NetworkLocalIP.get();
		if (!forcedText.empty())
		{
			uint32_t forced = 0;
			if (ParseDottedQuad(forcedText, forced))
				return Chose(forced, "set by NetworkLocalIP");

			spdlog::warn("NetworkLocalIP: '{}' is not an address, detecting instead", forcedText);
		}

		const int found = count ? *count : 0;
		const NetworkInterface* interfaces = Game::g_network_interfaces;

		uint32_t firstUsable = 0;
		int skipped = 0;

		for (int i = 0; i < found; i++)
		{
			const uint32_t ip = interfaces[i].ip_8;

			if (!IsUsable(ip))
			{
				skipped++;
				continue;
			}

			if (!IsPrivate(ip))
				return Chose(ip, "public address");

			if (!firstUsable)
				firstUsable = ip;
		}

		if (firstUsable)
			return Chose(firstUsable, skipped ? "LAN address, ignoring a loopback or link-local one"
				: "LAN address, no public one");

		// Nothing usable found; leave the original to make the same choice it
		// always did rather than hand back an address of zero.
		const uint32_t fallback = GetInterfaceIP_hook.thiscall<uint32_t>(count);

		static bool warned = false;
		if (!warned)
		{
			warned = true;
			spdlog::warn("NetworkLocalAddress: none of the machine's {} address(es) are usable, "
				"leaving the game to pick {}. Set NetworkLocalIP if nobody can join.",
				found, Dotted(fallback));
		}

		return fallback;
	}

public:
	std::string_view description() override
	{
		return "NetworkLocalAddress";
	}

	bool validate() override
	{
		return Settings::NetworkFixLocalAddress;
	}

	void declare_settings() override
	{
		Settings::NetworkFixLocalAddress.needs_restart();
		Settings::NetworkLocalIP.needs_restart();
	}

	bool apply() override
	{
		GetInterfaceIP_hook = safetyhook::create_inline(
			Module::exe_ptr(GameAddr::Network_GetInterfaceIP), GetInterfaceIP_dest);

		return !!GetInterfaceIP_hook;
	}

	static NetworkLocalAddress instance;
};
NetworkLocalAddress NetworkLocalAddress::instance;
#endif

class DefaultManualTransmission : public Hook
{
	inline static SafetyHookInline Sumo_TransmissionSelection_Init{};
	static char __fastcall destination2(uint8_t* thisptr)
	{
		char ret = Sumo_TransmissionSelection_Init.thiscall<char>(thisptr);

		*(int*)(thisptr + 0xE4) = 0; // prev selection = auto
		*(int*)(thisptr + 0xE8) = 1; // current selection = manual

		// This can force sprite to update to manual immediately, which should improve presentation
		// but this causes it to draw transmision menu while the animation for opening it plays out
		// (that anim also seems to show automatic selected despite this update, maybe the graphic for that animation has it selected...)
		//fn_0args_class sub_51BE30 = (fn_0args_class)0x51BE30;
		//sub_51BE30(thisptr + 0x34, 0);

		return ret;
	}

public:
	std::string_view description() override
	{
		return "DefaultManualTransmission";
	}

	bool validate() override
	{
		return Settings::DefaultManualTransmission;
	}

	void declare_settings() override
	{
		Settings::DefaultManualTransmission.needs_restart();
	}

	bool apply() override
	{
		Sumo_TransmissionSelection_Init = safetyhook::create_inline(Module::exe_ptr(0xDD250), destination2);

		return !!Sumo_TransmissionSelection_Init;
	}

	static DefaultManualTransmission instance;
};
DefaultManualTransmission DefaultManualTransmission::instance;

class EnableHollyCourse2 : public Hook
{
	// TODO: Percentage might not be affected by the holly 2 missions atm, letting it go above 100% might be neat

	inline static SafetyHookMid Sumo_IsRacerUnlocked_midhook{};
	inline static SafetyHookMid Sumo_IsRacerUnlocked_midhook2{};

	inline static SafetyHookMid Sumo_GetRacerRank_midhook{};
	inline static SafetyHookMid Sumo_GetRacerRank_midhook2{};

	inline static SafetyHookMid Sumo_RacerMenuInput_midhook{};
	inline static SafetyHookMid Sumo_RacerMenuInput_midhook2{};

	inline static SafetyHookMid Sumo_RacerSetupGame_midhook{};
	inline static SafetyHookMid Sumo_RacerSetupGame_midhook2{};

	inline static SafetyHookMid Sumo_RacerDrawRank_midhook{};
	inline static SafetyHookMid Sumo_RacerDrawRank_midhook2{};
	inline static SafetyHookMid Sumo_RacerDrawRank_midhook3{};

	inline static int isRaceHolly2 = false;
	static void Sumo_RacerSwitch7to6_dest(SafetyHookContext& ctx)
	{
		isRaceHolly2 = false;
		if (ctx.eax == 7)
		{
			isRaceHolly2 = true;
			ctx.eax = 6;
		}
	}

	static void Sumo_GetRankForHolly2_dest(SafetyHookContext& ctx)
	{
		if (isRaceHolly2)
			*(int*)(ctx.esp) = 3;
	}

	static void Sumo_IsRacerUnlocked_CheckHolly1Rank_dest(SafetyHookContext& ctx)
	{
		if (isRaceHolly2)
			*(int*)(ctx.esp) = 2;
	}

	static void Sumo_AddFlagForRacer7_dest(SafetyHookContext& ctx)
	{
		if (isRaceHolly2)
			ctx.ecx = (ctx.ecx & ~0x600) | 0x700; // 0x700 will let game load mix 2 course menu
	}

	static void Sumo_RacerSetupGame_SwitchToHolly2_dest(SafetyHookContext& ctx)
	{
		if (isRaceHolly2)
			*(int*)(ctx.esp + 8) = 2; // switch from race 3 to race 2, seems to be the race num for holly2 (despite PSP_MIX coming /after/ PS2_MIX, weird)
	}

	static void Sumo_RacerDrawRank_StringFix_eax_dest(SafetyHookContext& ctx)
	{
		if (ctx.eax >= 7)
		{
			ctx.eip += 7;
			ctx.ecx = 0x394; // "Perfect! Holly's got chills!"
		}
	}

	static void Sumo_RacerDrawRank_StringFix_edx_dest(SafetyHookContext& ctx)
	{
		if (ctx.edx >= 7)
			ctx.edx = 6;
	}

	static void Sumo_RacerDrawLockedRank_StringFix_eax_dest(SafetyHookContext& ctx)
	{
		if (ctx.eax >= 7)
		{
			ctx.eax = 6;
			// TODO: if EnableHollyCourse2 == 2, make this say something like
			// "To unlock, beat Holly 1 at Rank A!"
			// Sadly doesn't seem lang files include any string for that, might have to hardcode it
			// 
			//ctx.eip += 7;
			//ctx.ecx = 0x397; // Play Mix 01 on your Playstation Portable! (doesn't seem fitting...)
		}
	}

	// if Settings::EnableHollyCourse2 == 3, only draw holly2 sprite once holly1 is complete
	inline static SafetyHookMid Sumo_RacerMenuDraw_NumSprites_midhook{};
	static void Sumo_RacerMenuDraw_CheckHollyCompletion_dest(SafetyHookContext& ctx)
	{
		uint32_t edi = ctx.edi;
		uint32_t cmp_value = 7;

		static bool holly2unlocked_previous = false;
		bool holly2unlocked = Game::Sumo_CheckRacerUnlocked(7);
		if (holly2unlocked)
			cmp_value = 8; // allow loop to draw holly2 sprite

		// Patch selection structs to change whether holly2 can be selected, if holly2 state has changed at all
		if (holly2unlocked_previous != holly2unlocked)
		{
			holly2unlocked_previous = holly2unlocked;

			// Fix selection structs so course 2 can be selected
			Memory::VP::Patch(Module::exe_ptr(0x1CE430) + 0x4, holly2unlocked ? int(7) : int(-1)); // down from flagman 4
			Memory::VP::Patch(Module::exe_ptr(0x1CE460) + 0x8, holly2unlocked ? int(7) : int(4)); // right from holly 1

			// Allow selections to go in reverse, why not?
			Memory::VP::Patch(Module::exe_ptr(0x1CE400) + 0xC, int(3)); // left from flagman 1
			Memory::VP::Patch(Module::exe_ptr(0x1CE430) + 0x8, int(0)); // right from flagman 4
			Memory::VP::Patch(Module::exe_ptr(0x1CE440) + 0xC, holly2unlocked ? int(7) : int(6)); // left from clarissa
			Memory::VP::Patch(Module::exe_ptr(0x1CE470) + 0x8, int(4)); // right from holly 2
		}

		uintptr_t eflags = 0;

		// Update CF (Carry Flag) - if edi < 7 in an unsigned comparison
		if (edi < cmp_value) eflags |= (1 << 0);  // CF is the 0th bit

		ctx.eflags = eflags;
	}

public:
	std::string_view description() override
	{
		return "EnableHollyCourse2";
	}

	bool validate() override
	{
		return Settings::EnableHollyCourse2 != 0;
	}

	void declare_settings() override
	{
		Settings::EnableHollyCourse2.needs_restart();
	}

	bool apply() override
	{
		// Increase Sumo_RacerMenu alloc size to fit extra sprite
		Memory::VP::Patch(Module::exe_ptr(0x425A6) + 1, int(0x674 + 0xA0));

		// Move sprite_494 references to the new sprite slot at 0x674, so holly2 can go at 494
		Memory::VP::Patch(Module::exe_ptr(0xE817A) + 2, int(0x674));
		Memory::VP::Patch(Module::exe_ptr(0xE8A58) + 2, int(0x674));
		Memory::VP::Patch(Module::exe_ptr(0xE8AD0) + 2, int(0x674));
		Memory::VP::Patch(Module::exe_ptr(0xE8DFA) + 2, int(0x674));

		// Increase racer sprite count from 7 to 8
		Memory::VP::Patch(Module::exe_ptr(0xE815C) + 1, uint8_t(8));
		Memory::VP::Patch(Module::exe_ptr(0xE8A43) + 1, int(8));
		Memory::VP::Patch(Module::exe_ptr(0xE8AE5) + 1, uint8_t(8));

		if (Settings::EnableHollyCourse2 == 3) // 3 = only show after holly1 is completed, hide if not complete
			Sumo_RacerMenuDraw_NumSprites_midhook = safetyhook::create_mid(Module::exe_ptr(0xE8D0E), Sumo_RacerMenuDraw_CheckHollyCompletion_dest);
		else
		{
			Memory::VP::Patch(Module::exe_ptr(0xE8D0B) + 2, uint8_t(8));

			// Fix selection structs so course 2 can be selected
			Memory::VP::Patch(Module::exe_ptr(0x1CE430) + 0x4, int(7)); // down from flagman 4
			Memory::VP::Patch(Module::exe_ptr(0x1CE460) + 0x8, int(7)); // right from holly 1

			// Allow selections to go in reverse, why not?
			Memory::VP::Patch(Module::exe_ptr(0x1CE400) + 0xC, int(3)); // left from flagman 1
			Memory::VP::Patch(Module::exe_ptr(0x1CE430) + 0x8, int(0)); // right from flagman 4
			Memory::VP::Patch(Module::exe_ptr(0x1CE440) + 0xC, int(7)); // left from clarissa
			Memory::VP::Patch(Module::exe_ptr(0x1CE470) + 0x8, int(4)); // right from holly 2
		}

		// Switch racer number from 7 to 6 to satisfy some switch cases
		Sumo_IsRacerUnlocked_midhook = safetyhook::create_mid(Module::exe_ptr(0xE8414), Sumo_RacerSwitch7to6_dest);
		Sumo_RacerMenuInput_midhook = safetyhook::create_mid(Module::exe_ptr(0xE87C6), Sumo_RacerSwitch7to6_dest);

		// Hook IsRacerUnlocked to make it check holly1 rank before unlocking holly2
		if (Settings::EnableHollyCourse2 == 2 || Settings::EnableHollyCourse2 == 3)
			Sumo_IsRacerUnlocked_midhook2 = safetyhook::create_mid(Module::exe_ptr(0xE8537), Sumo_IsRacerUnlocked_CheckHolly1Rank_dest);

		// Hook GetRacerRank to let it fetch holly2 rank
		Sumo_GetRacerRank_midhook = safetyhook::create_mid(Module::exe_ptr(0xE82B4), Sumo_RacerSwitch7to6_dest);
		Sumo_GetRacerRank_midhook2 = safetyhook::create_mid(Module::exe_ptr(0xE83E0), Sumo_GetRankForHolly2_dest);

		// Fix stringID crash when holly2 is selected...
		Sumo_RacerDrawRank_midhook = safetyhook::create_mid(Module::exe_ptr(0xE8E3D), Sumo_RacerDrawRank_StringFix_eax_dest);
		Sumo_RacerDrawRank_midhook2 = safetyhook::create_mid(Module::exe_ptr(0xE8E4D), Sumo_RacerDrawRank_StringFix_edx_dest);

		// Change text for locked Holly 2
		Sumo_RacerDrawRank_midhook3 = safetyhook::create_mid(Module::exe_ptr(0xE8EED), Sumo_RacerDrawLockedRank_StringFix_eax_dest);

		// Hacky fix to handle adding flag for racer 7
		Sumo_RacerMenuInput_midhook2 = safetyhook::create_mid(Module::exe_ptr(0xE8928), Sumo_AddFlagForRacer7_dest);

		// Hook game setup func to make it setup as Holly for race 2
		Sumo_RacerSetupGame_midhook = safetyhook::create_mid(Module::exe_ptr(0xEEB54), Sumo_RacerSwitch7to6_dest);
		Sumo_RacerSetupGame_midhook2 = safetyhook::create_mid(Module::exe_ptr(0xEEC0B), Sumo_RacerSetupGame_SwitchToHolly2_dest);
		
		return true;
	}

	static EnableHollyCourse2 instance;
};
EnableHollyCourse2 EnableHollyCourse2::instance;

class ShowOutRunMilesOnMenu : public Hook
{
	inline static SafetyHookMid midhook = {};
	static void destination(SafetyHookContext& ctx)
	{
		char* text_NotSignedIn = (char*)(ctx.eax);
		char* text_OutRunMiles = Game::Sumo_GetStringFromId(0x21D);
		int numMiles = (int)*Game::Sumo_NumOutRunMiles;

		Game::Sumo_Printf("%s - %s %d", text_NotSignedIn, text_OutRunMiles, numMiles);
	}

public:
	std::string_view description() override
	{
		return "ShowOutRunMilesOnMenu";
	}

	bool validate() override
	{
		return Settings::ShowOutRunMilesOnMenu;
	}

	void declare_settings() override
	{
		Settings::ShowOutRunMilesOnMenu.needs_restart();
	}

	bool apply() override
	{
		constexpr int PrintSignedInStatus_NotLoggedIn_Addr = 0x413E2;

		Memory::VP::Nop(Module::exe_ptr(PrintSignedInStatus_NotLoggedIn_Addr), 5);
		midhook = safetyhook::create_mid(Module::exe_ptr(PrintSignedInStatus_NotLoggedIn_Addr), destination);

		return !!midhook;
	}

	static ShowOutRunMilesOnMenu instance;
};
ShowOutRunMilesOnMenu ShowOutRunMilesOnMenu::instance;

class DemonwareServerOverride : public Hook
{
	inline static SafetyHookInline bdPlatformSocket__getHostByName_hook = {};
	static uint32_t __cdecl destination(const char* name, void* a2, int a3)
	{
		spdlog::debug("getHostByName: overriding host {} to {}", name, Settings::DemonwareServerOverride.get());
		auto ret = bdPlatformSocket__getHostByName_hook.ccall<uint32_t>(Settings::DemonwareServerOverride.get().c_str(), a2, a3);
		return ret;
	}

	inline static SafetyHookInline InitNetwork = {};
	static void __cdecl InitNetwork_dest()
	{
		InitNetwork.call();

		WSADATA tmp;
		WSAStartup(0x202, &tmp);

		// Try port forwarding on UPnP thread.
		UPnP::refresh();
	}

	// The mappings are added without a lease, so the router keeps them until they're
	// deleted. WinMain gets back from GameMain_mb on every normal exit (menu, Alt+F4,
	// closing the window), with the game's own shutdown done but Winsock still up, as
	// InitNetwork_dest holds its own WSAStartup reference.
	inline static SafetyHookMid GameMainReturn_hook = {};
	static void GameMainReturn_dest(SafetyHookContext& ctx)
	{
		UPnP::shutdown();
	}

public:
	std::string_view description() override
	{
		return "DemonwareServerOverride";
	}

	bool validate() override
	{
		return !Settings::DemonwareServerOverride.get().empty();
	}

	void declare_settings() override
	{
		Settings::DemonwareServerOverride.needs_restart();
		Settings::DemonwareServerOverride.hidden(true);
	}

	bool apply() override
	{
		constexpr int InitNetwork_Addr = 0x5ACB0;
		InitNetwork = safetyhook::create_inline(Module::exe_ptr(InitNetwork_Addr), InitNetwork_dest);

		constexpr int WinMain_GameMainReturn_Addr = 0x181F4;
		GameMainReturn_hook = safetyhook::create_mid(Module::exe_ptr(WinMain_GameMainReturn_Addr), GameMainReturn_dest);

		constexpr int bdPlatformSocket__getHostByName_Addr = 0x1349B0;
		bdPlatformSocket__getHostByName_hook = safetyhook::create_inline(Module::exe_ptr(bdPlatformSocket__getHostByName_Addr), destination);

		// DW has a very simple check to see if hostname is an IP: if first digit is a number, it's an IP addr
		// this is unfortunate when google cloud gives hostnames that start with a number...
		// Disable isalpha check if our override isn't an IP address
		{
			constexpr int bdPlatformSocket__getHostByName_isalpha_Addr = 0x1349C7;

			bool isIPAddr = true;
			for (auto c : Settings::DemonwareServerOverride.get())
				if (isalpha(c))
				{
					isIPAddr = false;
					break;
				}

			if (!isIPAddr)
				Memory::VP::Nop(Module::exe_ptr(bdPlatformSocket__getHostByName_isalpha_Addr), 2);
		}

		return !!bdPlatformSocket__getHostByName_hook;
	}

	static DemonwareServerOverride instance;
};
DemonwareServerOverride DemonwareServerOverride::instance;

class RandomHighwayAnimSets : public Hook
{
	inline static SafetyHookMid GetBranchRenditionType_midhook = {};
	static void GetBranchRenditionType_dest(SafetyHookContext& ctx)
	{
		constexpr int br_step_tbl_Count = 15;
		constexpr int UniqueSetCount = 4;

		std::random_device rd;
		std::mt19937 g(rd());
		std::uniform_int_distribution<> distrib(0, UniqueSetCount - 1);

		ctx.eax = int(distrib(g));
		spdlog::debug("GetBranchRenditionType_dest: using set {}", int(ctx.eax));
	}

public:
	std::string_view description() override
	{
		return "RandomHighwayAnimSets";
	}

	bool validate() override
	{
		return Settings::RandomHighwayAnimSets;
	}

	void declare_settings() override
	{
		Settings::RandomHighwayAnimSets.needs_restart();
	}

	bool apply() override
	{
		constexpr int GetBranchRenditionType_HookAddr = 0x4D429;

		GetBranchRenditionType_midhook = safetyhook::create_mid(Module::exe_ptr(GetBranchRenditionType_HookAddr), GetBranchRenditionType_dest);
		return !!GetBranchRenditionType_midhook;
	}

	static RandomHighwayAnimSets instance;
};
RandomHighwayAnimSets RandomHighwayAnimSets::instance;

class RestoreJPClarissa : public Hook
{
	// Patch get_load_heroine_chrset to use the non-USA models
	// (oddly there are 3 USA models defined, but code only seems to use 2 of them?)

	inline static SafetyHookMid request_ending_data{};
	static void request_ending_data_dest(SafetyHookContext& ctx)
	{
		int* ea_scn_char = Module::exe_ptr<int>(0x3D3A7C);
		if (*ea_scn_char == 3)
			*ea_scn_char = 2;
	}

public:
	std::string_view description() override
	{
		return "RestoreJPClarissa";
	}

	bool validate() override
	{
		return Settings::RestoreJPClarissa;
	}

	void declare_settings() override
	{
		Settings::RestoreJPClarissa.needs_restart();
	}

	bool apply() override
	{
		constexpr int get_load_heroine_chrset_Addr1 = 0x88044 + 1;
		constexpr int get_load_heroine_chrset_Addr2 = 0x8804E + 1;

		// chrset 6 -> 5 (or 6 -> 7 if HiDefCharacters are used)
		Memory::VP::Patch(Module::exe_ptr<int>(get_load_heroine_chrset_Addr1), (Settings::UseHiDefCharacters ? ChrSet::CHR_DR_GH00 : ChrSet::CHR_DR_G00));
		// chrset 8 -> 7
		Memory::VP::Patch(Module::exe_ptr<int>(get_load_heroine_chrset_Addr2), ChrSet::CHR_DR_GH00);

		// ending cutscene fixes (switches CHR_GAL_USA -> CHR_GAL, and fixes cutscene code to make use of it)
		{
			constexpr int ending_char_tbl = 0x1A4618;
			constexpr int get_chrset_PatchAddr = 0xB5AE6;
			constexpr int request_ending_data_HookAddr = 0x529A5;

			// ending_char_tbl[1] xmt 0xCF -> 0xCE (obj_chr_gal_usa_pmt -> obj_chr_gal_pmt)
			Memory::VP::Patch(Module::exe_ptr<int>(ending_char_tbl + 4), 0xCE);

			// remove code that forces model 0xE to 0xF
			Memory::VP::Nop(Module::exe_ptr(get_chrset_PatchAddr), 5);

			// Switch ea_scn_char 3 to ea_scn_char 2 to allow new model to be displayed in ending cutscene
			request_ending_data = safetyhook::create_mid(Module::exe_ptr(request_ending_data_HookAddr), request_ending_data_dest);
		}

		return true;
	}

	static RestoreJPClarissa instance;
};
RestoreJPClarissa RestoreJPClarissa::instance;

class CommandLineArguments : public Hook
{
	const static int Win32_CfgRead_Addr = 0xE4D0;

	inline static SafetyHookInline hook_orig = {};
	static void destination(char* cfgFileName)
	{
		hook_orig.call(cfgFileName);

		// game settings that we want to override after game has loaded in config file

		int argc;
		LPWSTR* argv = CommandLineToArgvW(GetCommandLineW(), &argc);
		if (!argv)
			return;

		for (int i = 1; i < argc; ++i)
		{
			try
			{
				if (!wcsicmp(argv[i], L"-width") && i + 1 < argc)
					Game::screen_resolution->x = std::stol(argv[++i], 0, 0);
				else if (!wcsicmp(argv[i], L"-height") && i + 1 < argc)
					Game::screen_resolution->y = std::stol(argv[++i], 0, 0);
				else if ((!wcsicmp(argv[i], L"-antialiasing") || !wcsicmp(argv[i], L"-aa")) && i + 1 < argc)
					*Game::D3DAntialiasing = std::stol(argv[++i], 0, 0); // TODO: clamp to valid AA options
				else if (!wcsicmp(argv[i], L"-window") || !wcsicmp(argv[i], L"-windowed") || !wcsicmp(argv[i], L"-w"))
					*Game::D3DWindowed = 1;
				else if (!wcsicmp(argv[i], L"-fullscreen") || !wcsicmp(argv[i], L"-fs"))
					*Game::D3DWindowed = 0;
				else if (!wcsicmp(argv[i], L"-fog"))
					*Game::D3DFogEnabled = 1;
				else if (!wcsicmp(argv[i], L"-nofog"))
					*Game::D3DFogEnabled = 0;
			}
			catch (...) {}
		}

		LocalFree(argv);
	}

public:
	std::string_view description() override
	{
		return "CommandLineArguments";
	}

	bool validate() override
	{
		return true;
	}

	bool apply() override
	{
		// cmd-line args we want to apply before game runs
		// TODO: should probably merge this into Settings::read somehow
		int argc;
		LPWSTR* argv = CommandLineToArgvW(GetCommandLineW(), &argc);
		if (!argv)
			return true; // no cmd-line so hook is pointless..

		for (int i = 1; i < argc; ++i)
		{
			try
			{
				if (!wcsicmp(argv[i], L"-SkipIntros"))
				{
					spdlog::info("CommandLineArguments: SkipIntroLogos = true");
					Settings::SkipIntroLogos = true;
				}
				else if (!wcsicmp(argv[i], L"-OuttaTime")) // same arg as FXT wrapper
				{
					spdlog::info("CommandLineArguments: DisableCountdownTimer = true");
					Settings::DisableCountdownTimer = true;
				}
				else if (!wcsicmp(argv[i], L"-LevelSelect"))
				{
					spdlog::info("CommandLineArguments: EnableLevelSelect = true");
					Settings::EnableLevelSelect = true;
					Settings::SkipIntroLogos = true;
				}
			}
			catch (...) {}
		}
		LocalFree(argv);

		hook_orig = safetyhook::create_inline(Module::exe_ptr(Win32_CfgRead_Addr), destination);
		return !!hook_orig;
	}

	static CommandLineArguments instance;
};
CommandLineArguments CommandLineArguments::instance;

class GameDefaultConfigOverride : public Hook
{
public:
	std::string_view description() override
	{
		return "GameDefaultConfigOverride";
	}

	bool validate() override
	{
		return true;
	}

	void declare_settings() override
	{
		Settings::AutoDetectResolution.needs_restart();
		Settings::SkipIntroLogos.needs_restart();
		Settings::DisableCountdownTimer.needs_restart();
	}

	bool apply() override
	{
		// Some versions of the game include an outrun2006.ini by mistake, if it's older than 3 months it's likely not the users.
		// We'll just delete it if that's the case.
		// (if it was the users config and we delete by accident, the damage is minimal, and we tell user how to prevent it in log too)
		const std::filesystem::path configPath = "outrun2006.ini";
		if (std::filesystem::exists(configPath))
		{
			const auto lastWrite = std::filesystem::last_write_time(configPath);
			const auto now = std::filesystem::file_time_type::clock::now();

			const DWORD attributes = GetFileAttributesW(configPath.c_str());

			const bool hidden = attributes != INVALID_FILE_ATTRIBUTES && (attributes & FILE_ATTRIBUTE_HIDDEN) != 0;
			const bool readOnly = attributes != INVALID_FILE_ATTRIBUTES && (attributes & FILE_ATTRIBUTE_READONLY) != 0;

			if (!hidden && !readOnly && now - lastWrite > std::chrono::days(90))
			{
				std::filesystem::remove(configPath);
				spdlog::warn("GameDefaultConfigOverride: deleted old outrun2006.ini (older than 3 months - set file to read-only or hidden to prevent in future)");
			}
		}

		// Override the default settings used when game INI doesn't exist/is empty
		// (these can still be overridden via INI if needed)

		if (Settings::SkipIntroLogos)
			*Game::Sumo_IntroLogosEnable = false;
		if (Settings::DisableCountdownTimer)
			*Game::Sumo_CountdownTimerEnable = false;

		if (Settings::AutoDetectResolution)
		{
			// Use the width/height of the primary screen
			int width = GetSystemMetrics(SM_CXSCREEN);
			int height = GetSystemMetrics(SM_CYSCREEN);
			if (width < 640 || height < 480)
				return false; // bail out if resolution is less than the default

			Game::screen_resolution->x = width;
			Game::screen_resolution->y = height;

			*Game::D3DFogEnabled = true;
			*Game::D3DWindowed = true;
			*Game::D3DAntialiasing = 2;
			*Game::CfgLanguage = 0;

			spdlog::info("GameDefaultConfigOverride: default resolution set to {}x{}, windowed enabled, fog enabled, antialiasing 2", width, height);
		}

		return true;
	}

	static GameDefaultConfigOverride instance;
};
GameDefaultConfigOverride GameDefaultConfigOverride::instance;

class EnableLevelSelect : public Hook
{
	inline static SafetyHookMid midhook = {};
	static void destination(SafetyHookContext& ctx)
	{
		// Game checked SwitchNow(0x10) which checks for X/horn press
		// but because of how we force level-select to show, that will display sumo sign-in screen instead...
		// we'll add an extra SwitchNow(0x100) check here to check for LS press as well
		
		if (Game::SwitchNow(0x100))
			ctx.eax = 1;
		if (GetAsyncKeyState(VK_SHIFT))
			ctx.eax = 1;
	}

public:
	std::string_view description() override
	{
		return "EnableLevelSelect";
	}

	bool validate() override
	{
		return Settings::EnableLevelSelect;
	}

	void declare_settings() override
	{
		Settings::EnableLevelSelect.needs_restart();
	}

	bool apply() override
	{
		// Change the param for "GetMenuForId" call from 0 to 0x1B
		constexpr int SumoFrontEnd__eventStep1_GetMenuForIdCall_Param = 0x45756 + 1;
		constexpr int SumoLevelSelect__update_SwitchNowResult_Addr = 0xE7838;
		Memory::VP::Patch(Module::exe_ptr(SumoFrontEnd__eventStep1_GetMenuForIdCall_Param), uint8_t(0x1B));

		midhook = safetyhook::create_mid(Module::exe_ptr(SumoLevelSelect__update_SwitchNowResult_Addr), destination);
		return !!midhook;
	}

	static EnableLevelSelect instance;
};
EnableLevelSelect EnableLevelSelect::instance;
