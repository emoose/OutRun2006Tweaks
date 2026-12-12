#define WIN32_LEAN_AND_MEAN
#include <Windows.h>
#include <shellapi.h>
#include "hook_mgr.hpp"
#include "plugin.hpp"
#include "game_addrs.hpp"
#include <random>
#include <cmath>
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
	Setting<bool> AllowMalePassengers{ "Misc", "AllowMalePassengers", false,
		"Lets a guy ride along when a girl drives with AllowCharacterSelection. Guys use the girls' passenger animations." };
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
					std::memcpy(outputData, outputBlob.pbData, min(int(outputBlob.cbData), dataLength));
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

	inline static uintptr_t* rd_chara_tbl = nullptr;
	inline static SafetyHookInline MakeRobDataTable2_hook = {};
	static void __stdcall MakeRobDataTable2_dest()
	{
		MakeRobDataTable2_hook.stdcall();
		for (int chrset : MaleDriverChrsets)
			if (rd_chara_tbl[chrset])
				pin_leg_parts_to_hips(reinterpret_cast<uint8_t*>(rd_chara_tbl[chrset]));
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

	inline static SafetyHookInline AM2M_InitMotionData_hook = {};
	static int __cdecl AM2M_InitMotionData_dest(uint8_t* work, const uint8_t* mot, const uint8_t* base)
	{
		int skelSet = skeleton_set(work);
		pendingMotionSet = skelSet >= 0 ? detect_motion_set(mot, base, skelSet) : -1;
		int ret = AM2M_InitMotionData_hook.ccall<int>(work, mot, base);
		pendingMotionSet = -1;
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

		return UnfoldMdata_hook && AM2M_InitMotionData_hook;
	}

	static FixDriverMotionRetarget instance;
};
FixDriverMotionRetarget FixDriverMotionRetarget::instance;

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
