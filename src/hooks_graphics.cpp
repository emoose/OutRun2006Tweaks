#include "pch.hpp"

#include <bit>
#include <cstddef>

#include "shaders/brightness_ramp_ps.h"

namespace Settings
{
	Setting<int> SkyGlowStyle{ "Graphics", "SkyGlowStyle", 2,
		"Restores the glowing sky/track effect from the console versions.\n"
		"C2C glow only: C2C/arcade SP glow everywhere, only materials flagged to glow bloom, so the OutRun 2 stages show almost none.\n"
		"Xbox glow on OutRun 2 stages: the Xbox/original arcade OutRun 2 glow there (bright sky, clouds and road glow), C2C glow elsewhere.\n"
		"Xbox glow on all stages: as above, and on C2C stages the Xbox colour glow is added to their own glow where their row of the "
		"game's glow table has a threshold below 1.",
		{ "Disabled", "C2C glow only", "Xbox glow on OutRun 2 stages", "Xbox glow on all stages (experimental)" } };
	Setting<float> SkyGlowStrength{ "Graphics", "SkyGlowStrength", 1.0f,
		"How strong the glow is: 1 = as designed, 0 = none, 2 = twice as strong.", Range<float>{ 0.0f, 2.0f } };
	Setting<int> SkyGlowFactor{ "Graphics", "SkyGlowFactor", 4,
		"Resolution of the sky glow effect is divided by the factor value: use 1 for full resolution, or 4 for quarter-res "
		"(same factor as console).", Range<int>{ 1, 16 } };
	Setting<bool> SkyGlowTwoStep{ "Graphics", "SkyGlowTwoStep", true,
		"Reduces aliasing in the sky glow effect by handling the SkyGlowFactor in two steps. "
		"Likely not console-accurate, but can help reduce the aliasing with Factor = 4 or higher." };
	Setting<bool> RestoreXboxBrightness{ "Graphics", "RestoreXboxBrightness", false,
		"Restores the HDR effect from the Xbox releases, brightening up most areas of the game." };
	Setting<bool> RestoreXboxShading{ "Graphics", "RestoreXboxShading", true,
		"Restores shading the PC port dropped: car paint highlights, and the reflections and texture layers missing on traffic cars, rival cars and some course objects." };
	Setting<bool> RestoreXboxSpecular{ "Graphics", "RestoreXboxSpecular", true,
		"Part of RestoreXboxShading: the masked and tinted specular on car paint and reflective surfaces." };

	Setting<bool> RestoreXboxShadows{ "Graphics", "RestoreXboxShadows", true,
		"Restores the dynamic shadows the Xbox version casts from traffic cars, characters and props." };
	Setting<int> ShadowResolution{ "Graphics", "ShadowResolution", 2048,
		"Resolution of the restored car shadows; the Xbox used 512.", Range<int>{ 512, 8192 } };
	Setting<float> ShadowSlopeBias{ "Graphics", "ShadowSlopeBias", 0.5f,
		"Slope bias for the restored shadow map; raise to remove stripes on self-shadowed cars, lower if shadows lift away from them.",
		Range<float>{ 0.0f, 8.0f } };
	Setting<float> ShadowNormalOffset{ "Graphics", "ShadowNormalOffset", 1.0f,
		"Shadow map texels to move each surface out along its normal before the shadow test; raise to remove stripes where shadows meet a car, 0 to disable.",
		Range<float>{ 0.0f, 4.0f } };
	Setting<bool> CarShadowsFromModel{ "Graphics", "CarShadowsFromModel", true,
		"Cars cast their restored shadow from the car itself: traffic and rival cars instead of a rough stand-in shape." };
	Setting<bool> CarShadowsFromModelPlayer{ "Graphics", "CarShadowsFromModelPlayer", false,
		"Shadow taken from player car instead of its low detail stencil shadow." };
	Setting<float> CarShadowBlobInShadow{ "Graphics", "CarShadowBlobInShadow", 1.0f,
		"Strength of the shadow under cars where it overlaps a cast shadow. Lower to soften the light band between the two; 1 for the original look.",
		Range<float>{ 0.0f, 1.0f } };
	Setting<bool> FixCarShadowSeams{ "Graphics", "FixCarShadowSeams", true,
		"Removes the seam down the middle of traffic and rival car shadows, and the dark line along their edge." };
	Setting<float> CarBaseShadowOpacity{ "Graphics", "CarBaseShadowOpacity", 1.0f,
		"Restores the player car base shadow that was included in other C2C ports. Opacity = 1.0 can help mask some issues "
		"with the stencil shadowing; Xbox C2C uses 0.5, but that makes it very transparent on PC.", Range<float>{ 0.0f, 1.0f } };


	Setting<bool> ForcePixelShader14{ "Graphics", "ForcePixelShader14", false,
		"Builds the game's pixel shaders as ps_1_4, which it otherwise only does on AMD cards." };

	Setting<bool> UseHiDefCharacters{ "Graphics", "UseHiDefCharacters", true,
		"Forces hi-def versions of Alberto/Jennifer/Clarissa during gameplay." };
	Setting<bool> DualQuaternionSkinning{ "Graphics", "DualQuaternionSkinning", true,
		"Stops characters' shoulders and joints caving in when they raise or bend their arms, and lifts the guys' shoulders with a raised arm." };

	Setting<int> AnisotropicFiltering{ "Graphics", "AnisotropicFiltering", 16,
		"1 - 16, 0 to leave it at games default.", Range<int>{ 0, 16 } };
	Setting<int> ReflectionResolution{ "Graphics", "ReflectionResolution", 1024,
		"Resolution used for car reflections, games default is 128x128, 1024x1024 seems a reasonable improvement.",
		Range<int>{ 0, 8192 } };
	Setting<float> ReflectionUpdateRate{ "Graphics", "ReflectionUpdateRate", 0.5f,
		"How much of the car reflection to redraw each frame: 1.0 redraws all faces every frame, 0.5 spreads it over two frames (games default).", Range<float>{ 0.0f, 1.0f } };
	Setting<bool> TransparencySupersampling{ "Graphics", "TransparencySupersampling", true,
		"Allows game to enable 4x transparency supersampling, heavily reducing aliasing on things like barriers or cloth "
		"around the track edge. For best results use this with \"DX/ANTIALIASING = 2\" inside outrun2006.ini." };
	Setting<bool> ScreenEdgeCullFix{ "Graphics", "ScreenEdgeCullFix", true,
		"Fixes certain stage objects disappearing before they reach edge of screen, when playing at non-4:3 aspect ratio." };
	Setting<bool> DisableVehicleLODs{ "Graphics", "DisableVehicleLODs", true,
		"Disables LODs on vehicles, reducing the ugly pop-in they have." };
	Setting<bool> DisableStageCulling{ "Graphics", "DisableStageCulling", true,
		"Disables culling of certain stage objects, so most distant objects won't obviously pop in to view." };
	Setting<bool> FixZBufferPrecision{ "Graphics", "FixZBufferPrecision", true,
		"Fixes Z-Buffer precision issues, greatly reducing z-fighting and distant object drawing issues "
		"(eg. signs/buildings will have much less pop-in)." };
	Setting<int> VSync{ "Performance", "VSync", 1,
		"Syncs rendering to your displays refresh rate to reduce screen tearing.",
		{ "Disabled", "Enabled", "Half-refresh-rate" } };

	Setting<bool> WindowedBorderless{ "Window", "WindowedBorderless", true,
		"Forces windowed mode to become borderless. (requires \"DX/WINDOWED = 1\" inside outrun2006.ini)" };
	Setting<int> WindowPositionX{ "Window", "WindowPositionX", 0,
		"Only applied if WindowedBorderless is set to true." };
	Setting<int> WindowPositionY{ "Window", "WindowPositionY", 0,
		"Only applied if WindowedBorderless is set to true." };
	Setting<bool> DisableDPIScaling{ "Window", "DisableDPIScaling", true,
		"Disables DPI scaling on game window, can help fix issues when screen DPI is set above 100%." };
}

class UseHiDefCharacters : public Hook
{
	inline static const char ChrDrGh00_path[] = "Media\\CHR_DR_GH00.bin";
	inline static const char ChrDrGh00_gamepath[] = "\\Media\\CHR_DR_GH00.bin";
	inline static const char ChrDrGh00Usa_path[] = "Media\\CHR_DR_GH00_USA.bin";
	inline static const char ChrDrGh00Usa_gamepath[] = "\\Media\\CHR_DR_GH00_USA.bin";

public:
	std::string_view description() override
	{
		return "UseHiDefCharacters";
	}

	bool validate() override
	{
		return Settings::UseHiDefCharacters;
	}

	void declare_settings() override
	{
		Settings::UseHiDefCharacters.needs_restart();
	}

	bool apply() override
	{
		// Switch Chr\CHR_DR_GH00*.bin usages to read from Media\CHR_DR_GH00*.bin instead, if they exist
		// (Chr\ versions are missing hair anims which Media\ versions fortunately include - Media\ versions are otherwise unused)
		{
			if (std::filesystem::exists(ChrDrGh00_path))
				Game::chrset_info[ChrSet::CHR_DR_GH00].bin_ptr = ChrDrGh00_gamepath;
			if (std::filesystem::exists(ChrDrGh00Usa_path))
				Game::chrset_info[ChrSet::CHR_DR_GH00_USA].bin_ptr = ChrDrGh00Usa_gamepath;
		}

		int* driver_chrsets = Module::exe_ptr<int>(0x2549B0);
		int* heroine_chrsets = Module::exe_ptr<int>(0x2549C8);

		// Both tables are indexed by character slot, so every character has an entry in
		// each: the passenger table's Alberto and the driver table's girls are only reached
		// when AllowCharacterSelection picks a girl to drive.

		// Switch Alberto CHR_DR_M00 -> CHR_DR_MH00
		driver_chrsets[0] = ChrSet::CHR_DR_MH00;
		heroine_chrsets[0] = ChrSet::CHR_DR_MH00;
		Memory::VP::Patch(Module::exe_ptr(0x87F41 + 1), { uint8_t(ChrSet::CHR_DR_MH00) }); // O2SP

		// Switch Jennifer CHR_DR_L00 -> CHR_DR_LH00
		driver_chrsets[3] = ChrSet::CHR_DR_LH00;
		heroine_chrsets[3] = ChrSet::CHR_DR_LH00;
		Memory::VP::Patch(Module::exe_ptr(0x8803A + 1), { uint8_t(ChrSet::CHR_DR_LH00) }); // O2SP

		// Switch Clarissa CHR_DR_G00_* -> CHR_DR_GH00_*
		driver_chrsets[4] = ChrSet::CHR_DR_GH00;
		heroine_chrsets[4] = ChrSet::CHR_DR_GH00; // (game code handles switching heroine_chrsets to USA variant, so we don't need to check RestoreJPClarissa here)

		// Clarissa O2SP code (this is also patched by RestoreJPClarissa, so make sure both set it to same value...)
		Memory::VP::Patch(Module::exe_ptr(0x88044 + 1), { Settings::RestoreJPClarissa ? uint8_t(ChrSet::CHR_DR_GH00) : uint8_t(ChrSet::CHR_DR_GH00_USA) });

		return true;
	}

	static UseHiDefCharacters instance;
};
UseHiDefCharacters UseHiDefCharacters::instance;

// The flat shadow models drawn under cars: the player car's base shadow and the
// traffic and rival car shadows. RestoreXboxShadows marks their draws so that
// RebuildPixelShaders can fade them where the shadow map already darkens the ground.
namespace ShadowBlobs
{
	inline std::unordered_set<uint32_t> Objects;
	inline bool Drawing = false;

	// Set while the player car is drawn into the shadow map, which its base
	// shadow must stay out of.
	inline bool CasterPass = false;
}

class RestoreCarBaseShadow : public Hook
{
	static void __cdecl CalcPeraShadow(int a1, int a2, int a3, float a4)
	{
		// These call sites were nullsub_1 calls on PC, so skipping the draw
		// restores exactly what the game did without the shadow.
		if (Settings::CarBaseShadowOpacity <= 0.f || ShadowBlobs::CasterPass)
			return;

		// CalcPeraShadow code from C2C Xbox
		EVWORK_CAR* car = Game::pl_car();

		ShadowBlobs::Objects.insert(uint32_t(a1));

		Game::mxPushLoadMatrix(&car->matrix_B0);
		Game::mxTranslate(0.0f, 0.05f, 0.0f);

		// Xbox C2C would multiply a4 by 0.5, halving the opacity, which on PC made it almost invisible..
		Game::DrawObjectAlpha_Internal(a1, a4 * Settings::CarBaseShadowOpacity, 0, -1);
		Game::mxPopMatrix();
	}

public:
	std::string_view description() override
	{
		return "RestoreCarBaseShadow";
	}

	bool apply() override
	{
		constexpr int DispCarModel_Common_HookAddr = 0x69EB4;
		constexpr int DispSelCarModel_HookAddr = 0x6AC76; // O2SP car selection
		constexpr int Sumo_DispSelCarModel_HookAddr = 0x6B766; // C2C car selection

		// These three funcs contain nullsub_1 calls which were CalcPeraShadow calls in O2SP / C2CXbox
		// We can't just hook nullsub_1 since a bunch of other nulled out code also calls it, instead we'll rewrite them to call our CalcPeraShadow func
		Memory::VP::InjectHook(Module::exe_ptr(DispCarModel_Common_HookAddr), CalcPeraShadow, Memory::HookType::Call);
		Memory::VP::InjectHook(Module::exe_ptr(DispSelCarModel_HookAddr), CalcPeraShadow, Memory::HookType::Call);
		Memory::VP::InjectHook(Module::exe_ptr(Sumo_DispSelCarModel_HookAddr), CalcPeraShadow, Memory::HookType::Call);

		return true;
	}

	static RestoreCarBaseShadow instance;
};
RestoreCarBaseShadow RestoreCarBaseShadow::instance;

// Traffic and rival car shadows are a flat mesh of two mirrored halves: u runs
// from 0 at each outer edge to exactly 1.0 down the centreline, over a half blob
// texture that is transparent in its u = 0 column and dark in its last. The
// materials ask for wrap addressing, so bilinear filtering averages each edge
// with the opposite one: the centreline comes out at half strength, a seam, and
// the outer edge picks up half the dark centre, a black line beside the car. The
// shadows authored with mirror addressing don't, and clamping these does the
// same: an edge sample repeats the edge texel.
class FixCarShadowSeams : public Hook
{
	static constexpr int GetOthcarInfoTable_Addr = 0x866C0;
	static constexpr int XmtsetTable_Addr = 0x3C2800;
	static constexpr int XmtsetTable_Count = 547;
	static constexpr int Xmtset_Size = 72;
	static constexpr int Xmtset_ObjNum = 12;
	static constexpr int Xmtset_ObjTbl = 32;

	static constexpr int Object_Size = 0x3C;
	static constexpr int Object_Header = 0x18;
	static constexpr int Object_VtxFormats = 0x30;
	static constexpr int Object_Materials = 0x34;
	static constexpr int Header_NumVtxFormats = 36;
	static constexpr int Header_NumMaterials = 44;
	static constexpr int VtxFormat_Size = 44;
	static constexpr int VtxFormat_BufferSize = 28;
	static constexpr int VtxFormat_Stride = 36;
	static constexpr int Material_Size = 88;
	static constexpr int Material_Attrib = 4;
	static constexpr int Material_Stage0TexAttrib = 8;

	// s_car_model -> lod[5] -> { body, cont }; body->Shadow_4, cont->field_10
	static constexpr int CarModel_LodCount = 5;
	static constexpr int Body_Shadow = 4;
	static constexpr int Cont_Shadow = 0x10;

	static constexpr uint32_t Address_Wrap = 1;
	static constexpr uint32_t Address_Clamp = 3;
	static constexpr uint32_t Blend_AlphaMask = 0xFF00;
	static constexpr uint32_t Blend_Alpha = 0x5400;  // SRCALPHA / INVSRCALPHA
	static constexpr int MaxShadowVertices = 32;

	static uint8_t* FindObject(uint32_t id)
	{
		const uint32_t set = id >> 16;
		const uint32_t index = id & 0xFFFF;
		if (id == 0xFFFFFFFF || set >= XmtsetTable_Count)
			return nullptr;

		uint8_t* xmtset = Module::exe_ptr<uint8_t>(XmtsetTable_Addr) + set * Xmtset_Size;
		auto** objects = *reinterpret_cast<uint8_t***>(xmtset + Xmtset_ObjTbl);
		if (!objects || !*objects || index >= *reinterpret_cast<uint32_t*>(xmtset + Xmtset_ObjNum))
			return nullptr;
		return *objects + index * Object_Size;
	}

	// Only a small all-alpha-blended mesh: some rival car files have the body as
	// their object 0.
	static bool IsShadowMesh(uint8_t* object)
	{
		auto* header = *reinterpret_cast<uint8_t**>(object + Object_Header);
		auto* formats = *reinterpret_cast<uint8_t**>(object + Object_VtxFormats);
		auto* materials = *reinterpret_cast<uint8_t**>(object + Object_Materials);
		if (!header || !formats || !materials)
			return false;

		int vertices = 0;
		const int numFormats = *reinterpret_cast<int*>(header + Header_NumVtxFormats);
		for (int f = 0; f < numFormats; f++)
		{
			const uint8_t* format = formats + f * VtxFormat_Size;
			const uint32_t stride = *reinterpret_cast<const uint32_t*>(format + VtxFormat_Stride);
			if (stride)
				vertices += *reinterpret_cast<const uint32_t*>(format + VtxFormat_BufferSize) / stride;
		}
		if (vertices == 0 || vertices > MaxShadowVertices)
			return false;

		const int numMaterials = *reinterpret_cast<int*>(header + Header_NumMaterials);
		for (int m = 0; m < numMaterials; m++)
			if ((*reinterpret_cast<uint32_t*>(materials + m * Material_Size + Material_Attrib) & Blend_AlphaMask) != Blend_Alpha)
				return false;
		return numMaterials > 0;
	}

	// Texture attribute words this switched from wrap to clamp, so that switching
	// the setting off only touches those: a few shadows are authored with clamp.
	inline static std::unordered_set<uint32_t*> Clamped;

	static uint32_t SwapAddressing(uint32_t attrib, uint32_t from, uint32_t to)
	{
		for (int shift : { 10, 13 }) // U, then V
			if (((attrib >> shift) & 7) == from)
				attrib = (attrib & ~(7u << shift)) | (to << shift);
		return attrib;
	}

	static void UpdateShadow(uint32_t id, bool clamp)
	{
		uint8_t* object = FindObject(id);
		if (!object || !IsShadowMesh(object))
			return;
		ShadowBlobs::Objects.insert(id);

		auto* header = *reinterpret_cast<uint8_t**>(object + Object_Header);
		auto* materials = *reinterpret_cast<uint8_t**>(object + Object_Materials);
		const int numMaterials = *reinterpret_cast<int*>(header + Header_NumMaterials);
		for (int m = 0; m < numMaterials; m++)
		{
			auto* attrib = reinterpret_cast<uint32_t*>(materials + m * Material_Size + Material_Stage0TexAttrib);
			if (clamp)
			{
				const uint32_t swapped = SwapAddressing(*attrib, Address_Wrap, Address_Clamp);
				if (swapped != *attrib)
				{
					*attrib = swapped;
					Clamped.insert(attrib);
				}
			}
			else if (Clamped.erase(attrib))
				*attrib = SwapAddressing(*attrib, Address_Clamp, Address_Wrap);
		}
	}

	// The draw code looks the table up for every car it draws, so the shadow
	// models are checked here, once they have loaded, and again after a reload.
	inline static SafetyHookInline GetOthcarInfoTable_hook = {};
	static uint8_t* __cdecl GetOthcarInfoTable_dest(int kind)
	{
		uint8_t* entry = GetOthcarInfoTable_hook.ccall<uint8_t*>(kind);
		auto* carModel = entry ? *reinterpret_cast<uint8_t**>(entry) : nullptr;
		if (!carModel)
			return entry;

		const bool clamp = Settings::FixCarShadowSeams;
		for (int lod = 0; lod < CarModel_LodCount; lod++)
		{
			auto* model = reinterpret_cast<uint8_t**>(carModel)[lod];
			if (!model)
				continue;
			if (auto* body = reinterpret_cast<uint8_t**>(model)[0])
				UpdateShadow(*reinterpret_cast<uint32_t*>(body + Body_Shadow), clamp);
			if (auto* cont = reinterpret_cast<uint8_t**>(model)[1])
				UpdateShadow(*reinterpret_cast<uint32_t*>(cont + Cont_Shadow), clamp);
		}
		return entry;
	}

public:
	std::string_view description() override
	{
		return "FixCarShadowSeams";
	}

	bool apply() override
	{
		GetOthcarInfoTable_hook = safetyhook::create_inline(Module::exe_ptr(GetOthcarInfoTable_Addr), GetOthcarInfoTable_dest);
		return !!GetOthcarInfoTable_hook;
	}

	static FixCarShadowSeams instance;
};
FixCarShadowSeams FixCarShadowSeams::instance;

// psSetTextureColorOp is __usercall: eax is the stage, edx the op.
static uintptr_t PsSetTextureColorOp_Ptr = 0;
static __declspec(naked) void CallPsSetTextureColorOp(uint32_t /*stage*/, uint32_t /*op*/)
{
	__asm
	{
		push ebp
		mov  ebp, esp
		push ebx
		push esi
		push edi
		mov  eax, [ebp + 8]
		mov  edx, [ebp + 12]
		mov  ecx, PsSetTextureColorOp_Ptr
		call ecx
		pop  edi
		pop  esi
		pop  ebx
		mov  esp, ebp
		pop  ebp
		ret
	}
}

// Restores the console's lighting dynamic range, which the PC port didn't make
// use of, costing roughly a third of the sun on surfaces facing it.
//
// In the stage data the light diffuse is often authored between 1.00 - 1.64 on
// the original OR2 stages.
// The vertex shader ends on "mad oD0, r0, r2, r1", and oD0 is a colour output,
// which hardware clamps to 0.0 - 1.0. So saturate(N dot L) * material * 1.64 clips 
// at 1.0 and the pixel stage then modulates the texture by 1.0 instead of 1.64.
//
// The console keeps the same value under the clamp by working in a dynamic range
// of 2: the light diffuse is halved into the constant, the ambient half of the
// equation is scaled by CV_R_DRANGE (c16) to match, and the first texture stage
// then doubles the result back with D3DTOP_MODULATE2X. The arcade shader source
// names the constant "reciprocal of dynamic range" and comments the clamp.
//
class RestoreXboxBrightness : public Hook
{
	// (1) Doubling is chosen per shader by a flag holding the bound shader's id.
	// Only id 1, a shader combined from the VsUnit tables, has its lighting halved
	// and so wants doubling back. vsSelectVertexShader binds the shader and returns
	// without ever writing the flag; the one path that does write it is for an entry
	// carrying no shader, which writes zero, so the flag never holds 1.
	//
	// The hook adds the missing write where the shader is bound. esi holds the
	// shader entry there, and its third word is the id.
	//
	// When the flag changes, stage 0's colour op is also replayed, as the console
	// does. Without it a material whose texture state matches the previous draw
	// never rebuilds the pixel shader, so vsSetLightIntensity never runs for it.
	// After vsResetLight (which zeroes the flag and puts the full light diffuse
	// and c16 = 1 back) that draw keeps the doubling from before the reset
	// with unhalved lighting under it, and comes out twice as bright.
	static constexpr int SelectVertexShader_IdBranch_Addr = 0x106E9;
	static constexpr int Modulate2xFlag_Addr = 0x49EDD0;
	static constexpr int ShaderEntry_Id = 2;
	static constexpr int TextureColorOp_Addr = 0x49B5E4;
	static constexpr uint32_t Op_Custom = 27;

	inline static SafetyHookMid SelectVertexShader_hook = {};
	static void SelectVertexShader_dest(safetyhook::Context& ctx)
	{
		const uint32_t* entry = reinterpret_cast<const uint32_t*>(ctx.esi);
		if (!entry)
			return;

		uint32_t* flag = Module::exe_ptr<uint32_t>(Modulate2xFlag_Addr);
		if (*flag == entry[ShaderEntry_Id])
			return;
		*flag = entry[ShaderEntry_Id];

		if (!Settings::RestoreXboxBrightness)
			return;

		// The stored op is the promoted one, so a MODULATE2X that came from
		// promotion goes back in as the MODULATE that was asked for.
		uint32_t* colorOp = Module::exe_ptr<uint32_t>(TextureColorOp_Addr);
		uint32_t op = colorOp[0];
		if (op >= Op_Custom)
			return;
		if (op == Op_Modulate2x && *Module::exe_ptr<uint32_t>(IntensityState_Addr) == 1)
			op = Op_Modulate;

		colorOp[0] = Op_Custom;
		CallPsSetTextureColorOp(0, op);
	}

	// (2) The promotion has to be redone for every material. psSetTextureColorOp
	// has its own copy of it but only reaches that when the requested colour op
	// differs from the previous one, and it records the op unpromoted. Two materials
	// that both ask for MODULATE are then identical to that test even when their
	// shader ids differ, so the second inherits the first's MODULATE2X combiner and
	// its intensity_state.
	//
	// Promoting from a hook at the entry, with the in-function copy blanked, makes
	// the op reaching that test the promoted one. A differing shader id then reopens
	// it by itself, while an op that really is unchanged still short circuits and
	// avoids rebuilding the shader every draw.
	static constexpr int PsSetTextureColorOp_Addr = 0xB800;
	static constexpr int PsSetTextureColorOp_Inline_Addr = 0xB832;
	static constexpr int PsSetTextureColorOp_Inline_Size = 29;
	static constexpr int IntensityState_Addr = 0x49EDC8;
	static constexpr uint32_t Op_Modulate = 4;
	static constexpr uint32_t Op_Modulate2x = 5;

	inline static SafetyHookMid PsSetTextureColorOp_hook = {};
	static void PsSetTextureColorOp_dest(safetyhook::Context& ctx)
	{
		// __usercall: eax is the texture stage, edx the requested colour op.
		if (ctx.eax != 0 || !Settings::RestoreXboxBrightness)
			return;

		uint32_t* intensityState = Module::exe_ptr<uint32_t>(IntensityState_Addr);
		*intensityState = 0;

		if (ctx.edx != Op_Modulate)
			return;
		if (*Module::exe_ptr<uint32_t>(Modulate2xFlag_Addr) != 1)
			return;

		ctx.edx = Op_Modulate2x;
		*intensityState = 1;
	}

	// (3) Texture stage 0's MODULATE2X snippet is a copy of the plain MODULATE one
	// in both shader model tables, missing the shift that does the doubling. Stage 1
	// carries it in both. Bits 24 to 27 of a destination token hold the shift, where
	// 1 means _x2. Both tables need patching: a material landing on the untouched
	// one gets the halved light with nothing to double it back.
	static constexpr int Modulate2xShift_ps11_Addr = 0x21EB43;
	static constexpr int Modulate2xShift_ps14_Addr = 0x21EF97;

	// (4) vsSetLightIntensity uploads the halved diffuse and c16 only on the frame
	// the mode turns on, and vsSetDirctinalLight overwrites that same register with
	// the unhalved diffuse every frame after. Dropping the test re-uploads it per
	// material, which runs after the light setup rather than before it.
	static constexpr int IntensityLatch_Addr = 0x10D16;

public:
	std::string_view description() override
	{
		return "RestoreXboxBrightness";
	}

	bool apply() override
	{
		Memory::VP::Patch(Module::exe_ptr<uint8_t>(Modulate2xShift_ps11_Addr), uint8_t(0x81));
		Memory::VP::Patch(Module::exe_ptr<uint8_t>(Modulate2xShift_ps14_Addr), uint8_t(0x81));

		Memory::VP::Nop(Module::exe_ptr(IntensityLatch_Addr), 6);
		Memory::VP::Nop(Module::exe_ptr(PsSetTextureColorOp_Inline_Addr),
			PsSetTextureColorOp_Inline_Size);

		PsSetTextureColorOp_Ptr = reinterpret_cast<uintptr_t>(Module::exe_ptr(PsSetTextureColorOp_Addr));
		SelectVertexShader_hook = safetyhook::create_mid(
			Module::exe_ptr(SelectVertexShader_IdBranch_Addr), SelectVertexShader_dest);
		PsSetTextureColorOp_hook = safetyhook::create_mid(
			Module::exe_ptr(PsSetTextureColorOp_Addr), PsSetTextureColorOp_dest);

		return SelectVertexShader_hook && PsSetTextureColorOp_hook;
	}

	static RestoreXboxBrightness instance;
};
RestoreXboxBrightness RestoreXboxBrightness::instance;

// BuildPixelShaderFromCombiners_mb assembles each pixel shader from ps_1_x
// snippets looked up by the combiner encoding the material set up, standing in
// for the console's register combiners. Three things go missing on the way, and
// the builder is replaced by a copy that fixes them:
//
// (1) Stage 2 and 3 rows. The tables carry stage 0 and 1 rows only, apart from
// the shadow and headlight, so a texture on stage 2 or 3 with a plain modulate
// or env map has no row and is silently dropped: twelve of the traffic car
// materials lose their reflection, and Bay Area and the shared course objects
// lose a cube mapped layer. A stage 2 or 3 key is the stage 1 key with t2 or t3
// in place of t1, so the stage 1 row is used with the register swapped back.
// The base program, the texture loads, is generated the same way when the
// table has no row for that combination of stages.
//
// (2) Specular. The console's combiner stages can write v1, the vertex
// specular, and its final combiner adds v1 last, so a stage can mask or tint the
// highlight first. Env mapped paint turns it into specular * paint colour *
// (1 - paint alpha) * 4, the traffic cars mask it with a second texture, and
// paint with its env map on stage 0 zeroes it. ps_1_x cannot write v1, so the
// builder drops every entry whose output is v1 and adds the specular as the
// vertex shader left it. Here those entries write a stand-in in a temp register,
// r1 in ps_1_1 and r5 in ps_1_4 (the registers the tables give combiner r1): the
// first reads the real v1, later ones read the stand-in, and the tail adds it.
// A shader still using combiner r1 after that point is built without them.
//
// (3) The texture alpha blend rows, t * t.a + previous * (1 - t.a), are two
// instructions with combiner r1 as scratch, which the console's one combiner
// stage never touches, so anything held in r1 across stages is lost. They are
// replaced with a single lrp. The game's own ps_1_1 stage 0 row also reads
// 1 - t1.w, copied from the stage 1 row, and is corrected for the game's builder,
// which is still used when a shader here fails to assemble.
class RebuildPixelShaders : public Hook
{
	static constexpr int BuildPixelShader_Addr = 0xB200;
	static constexpr int UsePs14_Addr = 0x340C9C;
	static constexpr int CurrentShader_Addr = 0x55AEE8;

	// st_psd, as ConstructPixelShaderProgram lays it out: per combiner entry the
	// alpha and colour inputs and outputs, then the entry count and texture modes.
	static constexpr int Psd_Addr = 0x49BC28;
	static constexpr size_t Psd_Size = 0x108;
	static constexpr int PsdAlphaIn_Addr = 0x49BC28;
	static constexpr int PsdAlphaOut_Addr = 0x49BC9C;
	static constexpr int PsdRgbIn_Addr = 0x49BCC0;
	static constexpr int PsdRgbOut_Addr = 0x49BCF0;
	static constexpr int PsdCount_Addr = 0x49BD14;
	static constexpr int PsdTextureModes_Addr = 0x49BD18;
	static constexpr uint32_t MaxEntries = 9;

	// Rows of { key, key2, snippet }; a snippet's first token is a version token
	// that isn't copied. The ps_1_1 prelude and the tails are copied whole.
	static constexpr int Ps11Prelude_Addr = 0x21E9C8;
	static constexpr int BaseProg_ps11_Addr = 0x21F560;
	static constexpr int BaseProg_ps14_Addr = 0x21F5D0;
	static constexpr int ColorOp_ps11_Addr = 0x21F320;
	static constexpr int ColorOp_ps14_Addr = 0x21F440;
	static constexpr int AlphaOp_ps11_Addr = 0x21F240;
	static constexpr int AlphaOp_ps14_Addr = 0x21F2B0;
	static constexpr int Tail_ps11_Addr = 0x21EDC8;
	static constexpr int Tail_ps14_Addr = 0x21F21C;
	static constexpr int BaseProgRows = 9;
	static constexpr int ColorOpRows = 24;
	static constexpr int AlphaOpRows = 9;

	static constexpr int Ps11TextureAlphaBlend_Operand_Addr = 0x21EB8C;
	static constexpr uint32_t Operand_InvT1Alpha = 0xB6FF0001;
	static constexpr uint32_t Operand_InvT0Alpha = 0xB6FF0000;

	static constexpr uint32_t EndToken = 0x0000FFFF;
	static constexpr uint32_t V1Source = 0x90E40001;

	// Combiner operand bytes: low nibble the register, 0x10 the alpha channel,
	// top three bits the input mapping (0 identity, 0x20 invert).
	static constexpr uint32_t CombinerReg_Zero = 0x0;
	static constexpr uint32_t CombinerReg_C0 = 0x1;
	static constexpr uint32_t CombinerReg_C1 = 0x2;
	static constexpr uint32_t CombinerReg_V0 = 0x4;
	static constexpr uint32_t CombinerReg_V1 = 0x5;
	static constexpr uint32_t CombinerReg_T0 = 0x8;
	static constexpr uint32_t CombinerReg_T1 = 0x9;
	static constexpr uint32_t CombinerReg_T3 = 0xB;
	static constexpr uint32_t CombinerReg_R1 = 0xD;

	// Shader token register types
	static constexpr uint32_t RegType_Temp = 0;
	static constexpr uint32_t RegType_Texture = 3;

	static uint32_t RegisterType(uint32_t token)
	{
		return ((token >> 28) & 7) | ((token >> 8) & 0x18);
	}

	struct SnippetOverride
	{
		uint32_t key, key2;
		uint32_t ps11[6], ps14[6]; // version token, lrp, dst, 3 sources
	};
	static constexpr SnippetOverride ColorOverrides[] =
	{
		// stage 0: lrp r0.xyz, t0.w, t0, v0
		{ 0x08180438, 0x00C00,
			{ 0xFFFF0101, 0x00000012, 0x80070000, 0xB0FF0000, 0xB0E40000, 0x90E40000 },
			{ 0xFFFF0104, 0x00000012, 0x80070004, 0x80FF0000, 0x80E40000, 0x90E40000 } },
		// stage 1: lrp r0.xyz, t1.w, t1, r0
		{ 0x09190C39, 0x00C00,
			{ 0xFFFF0101, 0x00000012, 0x80070000, 0xB0FF0001, 0xB0E40001, 0x80E40000 },
			{ 0xFFFF0104, 0x00000012, 0x80070004, 0x80FF0001, 0x80E40001, 0x80E40004 } },
	};

	// Override snippets carry no end token; AppendSnippet stops at their size.
	static const uint32_t* FindOverride(int tableAddr, uint32_t key, uint32_t key2, bool ps14, size_t& size)
	{
		if (tableAddr != ColorOp_ps11_Addr && tableAddr != ColorOp_ps14_Addr)
			return nullptr;
		for (const auto& o : ColorOverrides)
			if (o.key == key && o.key2 == key2)
			{
				size = std::size(o.ps11);
				return ps14 ? o.ps14 : o.ps11;
			}
		return nullptr;
	}

	static const uint32_t* FindSnippet(int tableAddr, int rows, uint32_t key, uint32_t key2, bool matchKey2)
	{
		const uint32_t* table = Module::exe_ptr<uint32_t>(tableAddr);
		for (int i = 0; i < rows; i++)
		{
			const uint32_t* row = table + i * 3;
			if (row[0] == key && (!matchKey2 || row[1] == key2))
				return reinterpret_cast<const uint32_t*>(uintptr_t(row[2]));
		}
		return nullptr;
	}

	// Copies a snippet, moving its stage 1 texture to `stage` when that isn't 1.
	// Texture n is tn in ps_1_1 and rn in ps_1_4, where the tables never use r1 for
	// anything else.
	static void AppendSnippet(std::vector<uint32_t>& out, const uint32_t* snippet, bool ps14, uint32_t stage = 1, size_t size = 0)
	{
		const uint32_t textureType = ps14 ? RegType_Temp : RegType_Texture;
		for (const uint32_t* t = snippet + 1; size ? t < snippet + size : *t != EndToken; t++)
		{
			uint32_t token = *t;
			if (stage != 1 && (token & 0x80000000) && RegisterType(token) == textureType && (token & 0x7FF) == 1)
				token = (token & ~0x7FFu) | stage;
			out.push_back(token);
		}
	}

	// A stage 2 or 3 key with its texture written as t1, or 0 when the key reads
	// no stage 2 or 3 texture, mixes it with t1, or reads the stage's combiner
	// constants, which sit in different registers for each stage.
	static uint32_t KeyAsStage1(uint32_t key, uint32_t& stage)
	{
		stage = 0;
		for (int i = 0; i < 4; i++)
		{
			const uint32_t reg = (key >> (i * 8)) & 0xF;
			if (reg == CombinerReg_T1 || reg == CombinerReg_C0 || reg == CombinerReg_C1)
				return 0;
			if (reg > CombinerReg_T1 && reg <= CombinerReg_T3)
			{
				if (stage && stage != reg - CombinerReg_T0)
					return 0;
				stage = reg - CombinerReg_T0;
			}
		}
		if (!stage)
			return 0;

		uint32_t result = key;
		for (int i = 0; i < 4; i++)
			if (((key >> (i * 8)) & 0xF) == CombinerReg_T0 + stage)
				result = (result & ~(0xFu << (i * 8))) | (CombinerReg_T1 << (i * 8));
		return result;
	}

	inline static std::set<std::pair<uint32_t, uint32_t>> LoggedMissing;

	// The shadow map's combiner entries on stage 3, as RestoreXboxShadows sets them.
	static constexpr uint32_t ShadowAdd_In = 0x01200B20;
	static constexpr uint32_t ShadowAdd_Out = 0x00D00;
	static constexpr uint32_t ShadowMul_In = 0x0C0D0000;
	static constexpr uint32_t ShadowMul_Out = 0x000C0;

	// r0 = r0 * 1 and r0.a kept, entries whose snippets are empty.
	static constexpr uint32_t NoOpColor_In = 0x0C200000;
	static constexpr uint32_t NoOpColor_Out = 0x000C0;
	static constexpr uint32_t NoOpAlpha_In = 0x1C301010;
	static constexpr uint32_t NoOpAlpha_Out = 0x000C0;

	static bool AppendOp(std::vector<uint32_t>& out, int tableAddr, int rows, uint32_t key, uint32_t key2, bool ps14)
	{
		auto tryKey = [&](uint32_t k, uint32_t stage)
		{
			size_t size = 0;
			if (const uint32_t* op = FindOverride(tableAddr, k, key2, ps14, size))
			{
				AppendSnippet(out, op, ps14, stage, size);
				return true;
			}
			if (const uint32_t* op = FindSnippet(tableAddr, rows, k, key2, true))
			{
				AppendSnippet(out, op, ps14, stage);
				return true;
			}
			return false;
		};

		if (tryKey(key, 1))
			return true;

		uint32_t stage;
		const uint32_t stage1Key = KeyAsStage1(key, stage);
		return stage1Key && tryKey(stage1Key, stage);
	}

	// Whether any instruction in tokens[from..] writes temp register n. Snippets
	// hold no comments or defs, so every instruction is an opcode, a destination
	// and its sources.
	static bool WritesTemp(const std::vector<uint32_t>& tokens, size_t from, uint32_t n)
	{
		for (size_t i = from; i < tokens.size();)
		{
			uint32_t sources;
			switch (tokens[i] & 0xFFFF)
			{
			case 0x01: sources = 1; break;                                  // mov
			case 0x02: case 0x03: case 0x05: case 0x08: case 0x09: sources = 2; break; // add sub mul dp3 dp4
			case 0x04: case 0x12: case 0x50: case 0x53: sources = 3; break; // mad lrp cnd cmp
			default: return true;
			}
			if (i + 1 >= tokens.size())
				return true;
			const uint32_t dst = tokens[i + 1];
			if (RegisterType(dst) == RegType_Temp && (dst & 0x7FF) == n)
				return true;
			i += 2 + sources;
		}
		return false;
	}

	static void LogMissing(const char* kind, uint32_t key, uint32_t key2)
	{
		if (LoggedMissing.insert({ key, key2 }).second)
			spdlog::info("RebuildPixelShaders: no {} snippet for {:08X} / {:05X}, dropped as the game does", kind, key, key2);
	}

	static bool AppendBaseProgram(std::vector<uint32_t>& out, bool ps14)
	{
		const uint32_t modes = *Module::exe_ptr<uint32_t>(PsdTextureModes_Addr);
		if (const uint32_t* base = FindSnippet(ps14 ? BaseProg_ps14_Addr : BaseProg_ps11_Addr, BaseProgRows, modes, 0, false))
		{
			AppendSnippet(out, base, ps14);
			return true;
		}

		// Five bits of texture mode per stage; every row in the tables uses 1, a
		// plain texture load.
		for (uint32_t stage = 0; stage < 4; stage++)
		{
			const uint32_t mode = (modes >> (stage * 5)) & 0x1F;
			if (mode == 0)
				continue;
			if (mode != 1)
				return false;

			if (ps14)
				out.insert(out.end(), { 0x00000042, 0x800F0000 | stage, 0xB0E40000 | stage }); // texld rn, tn
			else
				out.insert(out.end(), { 0x00000042, 0xB00F0000 | stage }); // tex tn
		}
		return true;
	}

	static bool ByteUsesR1(uint32_t value)
	{
		for (int i = 0; i < 4; i++)
			if (((value >> (i * 8)) & 0xF) == CombinerReg_R1)
				return true;
		return false;
	}

	static bool OutputUsesR1(uint32_t value)
	{
		return (value & 0xF) == CombinerReg_R1 || ((value >> 4) & 0xF) == CombinerReg_R1
			|| ((value >> 8) & 0xF) == CombinerReg_R1;
	}

	// Source token for a combiner operand byte, or 0 if it can't be expressed.
	static uint32_t Operand(uint32_t b, bool ps14, uint32_t standIn, bool standInLive)
	{
		const uint32_t reg = b & 0xF;
		const uint32_t mapping = b & 0xE0;
		if (mapping != 0x00 && mapping != 0x20)
			return 0;

		uint32_t token;
		if (reg == CombinerReg_V1)
			token = standInLive ? (0x80000000 | standIn) : 0x90000001;
		else if (reg == CombinerReg_V0)
			token = 0x90000000;
		else if (reg >= CombinerReg_T0 && reg <= CombinerReg_T3)
			token = ps14 ? (0x80000000 | (reg - CombinerReg_T0)) : (0xB0000000 | (reg - CombinerReg_T0));
		else
			return 0;

		token |= (b & 0x10) ? 0x00FF0000 : 0x00E40000; // .w replicated, or .xyzw
		if (mapping == 0x20)
			token |= 0x06000000; // 1 - x
		return token;
	}

	// What v1 holds for the rest of the shader: the vertex specular as it came in,
	// the stand-in register, or nothing, which costs no instruction at all.
	enum class V1State { Vertex, StandIn, Zero };

	// One entry writing v1: AB only, CD and the sum discarded.
	static bool EmitV1Entry(std::vector<uint32_t>& out, uint32_t in, uint32_t outWord, bool ps14, uint32_t standIn, V1State& state)
	{
		if ((in & 0xFFFF) != 0 || (outWord & 0xF0F) != 0)
			return false;

		uint32_t shift;
		switch (outWord >> 12)
		{
		case 0x00: shift = 0; break;
		case 0x10: shift = 1; break; // _x2
		case 0x20: shift = 2; break; // _x4
		default: return false;
		}

		const uint32_t a = in >> 24;
		const uint32_t b = (in >> 16) & 0xFF;
		auto isZero = [](uint32_t operand) { return (operand & 0xF) == CombinerReg_Zero && (operand & 0xE0) == 0; };
		auto readsV1 = [](uint32_t operand) { return (operand & 0xF) == CombinerReg_V1; };
		// An inverted zero would be 1 instead.
		if (((a & 0xF) == CombinerReg_Zero && !isZero(a)) || ((b & 0xF) == CombinerReg_Zero && !isZero(b)))
			return false;

		if (isZero(a) || isZero(b) || (state == V1State::Zero && (readsV1(a) || readsV1(b))))
		{
			state = V1State::Zero;
			return true;
		}

		const uint32_t srcA = Operand(a, ps14, standIn, state == V1State::StandIn);
		const uint32_t srcB = Operand(b, ps14, standIn, state == V1State::StandIn);
		if (!srcA || !srcB)
			return false;

		out.insert(out.end(), { 0x00000005, 0x800F0000 | (shift << 24) | standIn, srcA, srcB }); // mul
		state = V1State::StandIn;
		return true;
	}

	// A shadow model under a car is black texels faded by alpha. Where the shadow map
	// already darkens the ground its alpha is scaled down to this strength, so the
	// two shadows don't multiply into a dark core with a hard step at its edge.
	// The shadow map's compare result reaches every channel, alpha included. The
	// strength goes in c5, stage 2's second constant, which these single texture
	// materials never use.
	static float BlobStrength()
	{
		return ShadowBlobs::Drawing ? std::clamp(Settings::CarShadowBlobInShadow.get(), 0.0f, 1.0f) : 1.0f;
	}

	static bool BuildTokens(std::vector<uint32_t>& out, bool emulateV1, bool includeShadow)
	{
		const bool ps14 = *Module::exe_ptr<uint8_t>(UsePs14_Addr) != 0;
		const uint32_t standIn = ps14 ? 5 : 1;
		const float blobStrength = BlobStrength();

		out.clear();
		out.push_back(ps14 ? 0xFFFF0104 : 0xFFFF0101);
		if (blobStrength < 1.0f)
			out.insert(out.end(), { 0x00000051, 0xA00F0005, 0, 0, 0, std::bit_cast<uint32_t>(blobStrength) }); // def c5

		if (!ps14)
			for (const uint32_t* t = Module::exe_ptr<uint32_t>(Ps11Prelude_Addr); *t != EndToken; t++)
				out.push_back(*t);

		const size_t baseStart = out.size();
		if (!AppendBaseProgram(out, ps14))
			return false;

		// Stage 3 only ever holds the projected scene effects, the shadow map and the
		// headlight. ps_1_1 divides by w from the stage's texture transform flags;
		// ps_1_4 ignores those and wants the divide on the load itself.
		if (ps14)
			for (size_t t = baseStart; t + 2 < out.size(); t++)
				if (out[t] == 0x00000042 && out[t + 1] == 0x800F0003 && out[t + 2] == 0xB0E40003)
					out[t + 2] = 0xBAF40003; // texld r3, t3_dw.xyw

		const uint32_t* alphaIn = Module::exe_ptr<uint32_t>(PsdAlphaIn_Addr);
		const uint32_t* alphaOut = Module::exe_ptr<uint32_t>(PsdAlphaOut_Addr);
		const uint32_t* rgbIn = Module::exe_ptr<uint32_t>(PsdRgbIn_Addr);
		const uint32_t* rgbOut = Module::exe_ptr<uint32_t>(PsdRgbOut_Addr);
		const uint32_t count = std::min<uint32_t>(*Module::exe_ptr<uint32_t>(PsdCount_Addr) & 0xF, MaxEntries);

		V1State v1 = V1State::Vertex;
		bool shadowFactorLive = false;
		for (uint32_t i = 0; i < count; i++)
		{
			if ((rgbOut[i] & 0xF0) == (CombinerReg_V1 << 4))
			{
				if (!emulateV1)
					continue;
				if (!EmitV1Entry(out, rgbIn[i], rgbOut[i], ps14, standIn, v1))
					return false;
				continue;
			}

			// The shadow map's stage: r1 = shadow colour + t3, then r0 *= r1. The factor
			// is kept in the stage's own texture register instead, leaving r1 to the
			// specular stand-in, and clamped as the console's combiners clamp every
			// result; unclamped, lit surfaces come out 1.6 times as bright.
			if (rgbIn[i] == ShadowAdd_In && rgbOut[i] == ShadowAdd_Out)
			{
				if (!includeShadow)
					continue;
				if (ps14)
					out.insert(out.end(), { 0x00000002, 0x80170003, 0xA0E40006, 0x80E40003 }); // add_sat r3.xyz, c6, r3
				else
					out.insert(out.end(), { 0x00000002, 0xB0170003, 0xA0E40006, 0xB0E40003 }); // add_sat t3.xyz, c6, t3
				shadowFactorLive = true;
				continue; // its alpha half, r1.a, is never read
			}
			if (rgbIn[i] == ShadowMul_In && rgbOut[i] == ShadowMul_Out && !includeShadow)
				continue;
			if (shadowFactorLive && rgbIn[i] == ShadowMul_In && rgbOut[i] == ShadowMul_Out)
			{
				if (ps14)
					out.insert(out.end(), { 0x00000005, 0x80070004, 0x80E40004, 0x80E40003 }); // mul r4.xyz, r4, r3
				else
					out.insert(out.end(), { 0x00000005, 0x80070000, 0x80E40000, 0xB0E40003 }); // mul r0.xyz, r0, t3
				if (blobStrength < 1.0f)
				{
					if (ps14)
						out.insert(out.end(), { 0x00000002, 0x80180003, 0xA0FF0005, 0x80FF0003,   // add_sat r3.w, c5.w, r3.w
							0x00000005, 0x80080004, 0x80FF0004, 0x80FF0003 });                     // mul r4.w, r4.w, r3.w
					else
						out.insert(out.end(), { 0x00000002, 0xB0180003, 0xA0FF0005, 0xB0FF0003,   // add_sat t3.w, c5.w, t3.w
							0x00000005, 0x80080000, 0x80FF0000, 0xB0FF0003 });                     // mul r0.w, r0.w, t3.w
				}
				if (!AppendOp(out, ps14 ? AlphaOp_ps14_Addr : AlphaOp_ps11_Addr, AlphaOpRows, alphaIn[i], alphaOut[i], ps14))
					LogMissing("alpha", alphaIn[i], alphaOut[i]);
				continue;
			}

			// Checked after the shadow entries, which name r1 in their keys but are
			// emitted without it.
			const bool standInLive = v1 == V1State::StandIn;
			if (standInLive && (ByteUsesR1(rgbIn[i]) || OutputUsesR1(rgbOut[i])
				|| ByteUsesR1(alphaIn[i]) || OutputUsesR1(alphaOut[i])))
				return false;

			const size_t entryStart = out.size();
			if (!AppendOp(out, ps14 ? ColorOp_ps14_Addr : ColorOp_ps11_Addr, ColorOpRows, rgbIn[i], rgbOut[i], ps14))
				LogMissing("colour", rgbIn[i], rgbOut[i]);
			if (!AppendOp(out, ps14 ? AlphaOp_ps14_Addr : AlphaOp_ps11_Addr, AlphaOpRows, alphaIn[i], alphaOut[i], ps14))
				LogMissing("alpha", alphaIn[i], alphaOut[i]);

			// The stand-in shares a register with combiner r1, so a snippet using r1
			// as scratch would overwrite it.
			if (standInLive && WritesTemp(out, entryStart, standIn))
				return false;
		}

		// The tail adds v1: from the stand-in, or not at all when it was zeroed, the
		// add then becoming a mov of the other source.
		const uint32_t* tail = Module::exe_ptr<uint32_t>(ps14 ? Tail_ps14_Addr : Tail_ps11_Addr);
		for (size_t t = 0; tail[t] != EndToken; t++)
		{
			if (v1 == V1State::Zero && tail[t] == 0x00000002 && tail[t + 3] == V1Source)
			{
				out.insert(out.end(), { 0x00000001, tail[t + 1], tail[t + 2] });
				t += 3;
				continue;
			}
			out.push_back(v1 == V1State::StandIn && tail[t] == V1Source ? (0x80E40000 | standIn) : tail[t]);
		}
		out.push_back(EndToken);
		return true;
	}

	inline static std::set<std::string> LoggedFailures;

	// Once per combiner setup: what it held and the assembler's answer.
	static void LogFailedShader(const std::string& key, HRESULT hr, const std::vector<uint32_t>& tokens)
	{
		if (!LoggedFailures.insert(key).second)
			return;

		const uint32_t* rgbIn = Module::exe_ptr<uint32_t>(PsdRgbIn_Addr);
		const uint32_t* rgbOut = Module::exe_ptr<uint32_t>(PsdRgbOut_Addr);
		const uint32_t* alphaIn = Module::exe_ptr<uint32_t>(PsdAlphaIn_Addr);
		const uint32_t* alphaOut = Module::exe_ptr<uint32_t>(PsdAlphaOut_Addr);
		const uint32_t count = std::min<uint32_t>(*Module::exe_ptr<uint32_t>(PsdCount_Addr) & 0xF, MaxEntries);

		std::string entries;
		for (uint32_t i = 0; i < count; i++)
			entries += std::format(" {:08X}/{:05X}:{:08X}/{:05X}", rgbIn[i], rgbOut[i], alphaIn[i], alphaOut[i]);
		std::string dump;
		for (uint32_t t : tokens)
			dump += std::format(" {:08X}", t);

		spdlog::warn("RebuildPixelShaders: full shader failed (hr {:08X}), modes {:X}, entries{}", uint32_t(hr),
			*Module::exe_ptr<uint32_t>(PsdTextureModes_Addr), entries);
		spdlog::warn("RebuildPixelShaders: tokens{}", dump);
	}

	// The game's builder, with any shadow entries swapped for the do-nothing ones
	// for the one build.
	static IDirect3DPixelShader9* BuildWithoutShadow()
	{
		uint32_t* rgbIn = Module::exe_ptr<uint32_t>(PsdRgbIn_Addr);
		uint32_t* rgbOut = Module::exe_ptr<uint32_t>(PsdRgbOut_Addr);
		uint32_t* alphaIn = Module::exe_ptr<uint32_t>(PsdAlphaIn_Addr);
		uint32_t* alphaOut = Module::exe_ptr<uint32_t>(PsdAlphaOut_Addr);

		struct Saved { uint32_t i, rgbIn, rgbOut, alphaIn, alphaOut; };
		std::vector<Saved> saved;
		for (uint32_t i = 0; i < 9; i++)
		{
			const bool shadowEntry = (rgbIn[i] == ShadowAdd_In && rgbOut[i] == ShadowAdd_Out)
				|| (rgbIn[i] == ShadowMul_In && rgbOut[i] == ShadowMul_Out);
			if (!shadowEntry)
				continue;
			saved.push_back({ i, rgbIn[i], rgbOut[i], alphaIn[i], alphaOut[i] });
			rgbIn[i] = NoOpColor_In;
			rgbOut[i] = NoOpColor_Out;
			alphaIn[i] = NoOpAlpha_In;
			alphaOut[i] = NoOpAlpha_Out;
		}

		IDirect3DPixelShader9* shader = BuildPixelShader_hook.ccall<IDirect3DPixelShader9*>();

		for (const auto& e : saved)
		{
			rgbIn[e.i] = e.rgbIn;
			rgbOut[e.i] = e.rgbOut;
			alphaIn[e.i] = e.alphaIn;
			alphaOut[e.i] = e.alphaOut;
		}
		return shader;
	}

	// The game keys its own cache on a CRC of st_psd; this keys on st_psd itself,
	// plus the shader model.
	inline static std::unordered_map<std::string, IDirect3DPixelShader9*> ShaderCache;

	inline static SafetyHookInline BuildPixelShader_hook = {};
	static IDirect3DPixelShader9* __cdecl BuildPixelShader_dest()
	{
		IDirect3DPixelShader9** current = Module::exe_ptr<IDirect3DPixelShader9*>(CurrentShader_Addr);
		IDirect3DDevice9* device = Game::D3DDevice();
		if (!device || !Settings::RestoreXboxShading)
			return BuildPixelShader_hook.ccall<IDirect3DPixelShader9*>();

		uint8_t* usePs14 = Module::exe_ptr<uint8_t>(UsePs14_Addr);
		if (Settings::ForcePixelShader14)
			*usePs14 = 1;

		const bool specular = Settings::RestoreXboxSpecular;

		std::string key(reinterpret_cast<const char*>(Module::exe_ptr<uint8_t>(Psd_Addr)), Psd_Size);
		key.push_back(char(*usePs14));
		key.push_back(char(specular));
		const float blobStrength = BlobStrength();
		key.append(reinterpret_cast<const char*>(&blobStrength), sizeof(blobStrength));

		if (auto it = ShaderCache.find(key); it != ShaderCache.end())
		{
			*current = it->second;
			return it->second;
		}

		// A shader can run past the eight arithmetic slots ps_1_x allows. The shadow
		// goes first: the specular entries include the ones that switch a highlight
		// off, and losing those shows more than a missing shadow does. The game's own
		// builder is the last resort, and is never handed the shadow, which it would
		// add unclamped.
		static constexpr struct { bool specular, shadow; } Attempts[] =
			{ { true, true }, { true, false }, { false, true }, { false, false } };

		std::vector<uint32_t> tokens;
		IDirect3DPixelShader9* shader = nullptr;
		for (size_t a = 0; a < std::size(Attempts); a++)
		{
			if (Attempts[a].specular && !specular)
				continue;
			HRESULT hr = E_FAIL;
			if (BuildTokens(tokens, Attempts[a].specular, Attempts[a].shadow))
				hr = device->CreatePixelShader(reinterpret_cast<const DWORD*>(tokens.data()), &shader);
			if (SUCCEEDED(hr))
				break;
			shader = nullptr;
			if (a == 0)
				LogFailedShader(key, hr, tokens);
		}

		if (!shader)
		{
			spdlog::warn("RebuildPixelShaders: shader failed to assemble, falling back to the game's builder");
			return BuildWithoutShadow();
		}

		ShaderCache.emplace(std::move(key), shader);
		*current = shader;
		return shader;
	}

public:
	std::string_view description() override
	{
		return "RebuildPixelShaders";
	}

	static void PatchTextureAlphaBlendOperand(bool fix)
	{
		uint32_t* operand = Module::exe_ptr<uint32_t>(Ps11TextureAlphaBlend_Operand_Addr);
		if (*operand != Operand_InvT1Alpha && *operand != Operand_InvT0Alpha)
		{
			spdlog::warn("RebuildPixelShaders: ps_1_1 texture alpha blend not as expected, left as is");
			return;
		}
		Memory::VP::Patch(operand, fix ? Operand_InvT0Alpha : Operand_InvT1Alpha);
	}

	void declare_settings() override
	{
		Settings::ForcePixelShader14.hidden(true);
		Settings::RestoreXboxSpecular.hidden(true);
		Settings::RestoreXboxShading.watch([] { PatchTextureAlphaBlendOperand(Settings::RestoreXboxShading); });
	}

	bool apply() override
	{
		PatchTextureAlphaBlendOperand(Settings::RestoreXboxShading);

		// Always installed: the setting is read per build, so it can be switched while
		// the game runs. Shaders the game's builder cached keep whichever operand was
		// patched when they were built.
		BuildPixelShader_hook = safetyhook::create_inline(Module::exe_ptr(BuildPixelShader_Addr), BuildPixelShader_dest);
		return !!BuildPixelShader_hook;
	}

	static RebuildPixelShaders instance;
};
RebuildPixelShaders RebuildPixelShaders::instance;

// vsSetTextureTransformFlags is __usercall: the stage on the stack, the flags in eax.
static uintptr_t VsSetTextureTransformFlags_Ptr = 0;
static __declspec(naked) void CallVsSetTextureTransformFlags(uint32_t /*stage*/, uint32_t /*flags*/)
{
	__asm
	{
		push ebp
		mov  ebp, esp
		push ebx
		push esi
		push edi
		mov  eax, [ebp + 12]
		push dword ptr [ebp + 8]
		mov  ecx, VsSetTextureTransformFlags_Ptr
		call ecx
		add  esp, 4
		pop  edi
		pop  esi
		pop  ebx
		mov  esp, ebp
		pop  ebp
		ret
	}
}

// The console casts a shadow map from the traffic cars, the characters and the
// physics props. In scene 2 SetShadowProjection draws them, depth only, from the
// sun, into a 512 square target centred on the player car; in scenes 5 to 8
// SetShadow projects that map onto everything drawn through texture stage 3, using
// the NV2A's depth compare: lit where the map is further than the fragment, and
// shadow colour + compare, clamped, multiplying the result. The player car has its
// own stencil volume shadow and is not in the map.
//
// The PC port still draws the map every frame, but into a depth surface, which
// D3D9 cannot sample, so SetShadow_mb keeps the matrix and the colour and binds
// nothing. Four things restore it:
//  - the depth target becomes a D24S8 texture, which drivers with hardware shadow
//    maps sample as a filtered compare against the projected depth;
//  - the bias that maps light space to the map is in the console's units, texels
//    and 24 bit depth, where D3D9 wants 0 to 1;
//  - combined vertex shaders get the Tex3Effect fragment, the projected stage 3
//    coordinate the console adds while a scene effect is on, which the PC
//    shader combiner never includes;
//  - SetShadow_mb gets the rest of the console's setup: the texture, border
//    sampling, projected camera space coordinates and the combiner entries.
class RestoreXboxShadows : public Hook
{
	static constexpr int InitShadowProjection_Addr = 0x227C0;
	static constexpr int ShadowDepthSurface_Addr = 0x55AFCC;

	// The map is 512 square in four places: InitShadowProjection's depth surface
	// and colour target, and SetShadowProjection's viewport. The light projection
	// covers the same area at any size.
	static constexpr int ShadowDepthWidth_Addr = 0x227DC;
	static constexpr int ShadowDepthHeight_Addr = 0x227D7;
	static constexpr int ShadowColorWidth_Addr = 0x227FD;
	static constexpr int ShadowColorHeight_Addr = 0x227F8;
	static constexpr int ShadowViewportSize_Addr = 0x228D6;
	inline static int ShadowMapSize = 512;

	static constexpr int SetShadow_End_Addr = 0xC48B; // ebx: stage
	static constexpr int ClrShadow_End_Addr = 0xC545; // esi: stage

	// SetShadow_mb's light space to map bias, as the immediates it stores.
	static constexpr int ShadowBias_ScaleX_Addr = 0xC27B;
	static constexpr int ShadowBias_ScaleY_Addr = 0xC283;
	static constexpr int ShadowBias_ScaleZ_Addr = 0xC28B;
	static constexpr int ShadowBias_OffsetX_Addr = 0xC293;
	static constexpr int ShadowBias_OffsetY_Addr = 0xC29B;

	static constexpr int VsSetTextureTransformFlags_Addr = 0x11230;
	static constexpr int TexCoordSource_Addr = 0x55DED4;   // per stage
	static constexpr uint32_t TexCoordSource_CameraSpacePosition = 0x20000;
	static constexpr uint32_t TextureTransform_Projected4 = 0x104;


	// After Sumo_ShaderCombine has filled the vertex shader token buffer.
	static constexpr int ShaderCombined_Addr = 0xFE6F;
	static constexpr int VsTokenBuffer_Addr = 0x58AFE0;
	static constexpr size_t VsTokenBuffer_Size = 0x904 / 4;
	static constexpr int VsMaxSlots = 128; // vs_1_1

	// SetShadowProjection's game projection: half width at +12, half height at +8.
	static constexpr int ShadowProjectionParams_Addr = 0x351B2C;

	// Normal offset shadows. A surface nearly side-on to the sun has a depth that
	// changes a lot across one shadow map texel, so it compares against its own
	// stored depth and shadows itself in stripes; no depth bias fixes that without
	// lifting shadows off everything else. Moving the point looked up out along
	// its normal, by up to a texel or so, scaled by 1 - (N.L)^2 so surfaces facing
	// the sun barely move, clears it. In the combined shaders r11 holds the object
	// space position, r10 the object space normal and c37 the object space sun
	// direction; c50 is unused by the game and holds (1, 0, 0, offset).
	//
	// The effect projects through c51 to c54, which the game's vertex shaders never
	// read, and not through the matrix the game's own stage 3 effects use. That
	// matrix is the headlight's whenever one is lit, and models using this effect
	// would project the headlight texture onto themselves. c51 to c54 hold the shadow
	// matrix while the shadow map is bound and zero otherwise.
	static constexpr int NormalOffset_Const = 50;
	static constexpr int ShadowMatrix_Const = 51;
	static constexpr int NormalOffsetEffect_Slots = 11;
	static constexpr uint32_t NormalOffsetEffect[] = {
		0x08, 0x80080008, 0x80E4000A, 0xA0E40025,             // dp3 r8.w, r10, c37
		0x05, 0x80080008, 0x80FF0008, 0x80FF0008,             // mul r8.w, r8.w, r8.w
		0x02, 0x80080008, 0xA0000032, 0x81FF0008,             // add r8.w, c50.x, -r8.w
		0x0B, 0x80080008, 0x80FF0008, 0xA0AA0032,             // max r8.w, r8.w, c50.z
		0x05, 0x80080008, 0x80FF0008, 0xA0FF0032,             // mul r8.w, r8.w, c50.w
		0x04, 0x80070008, 0x80E4000A, 0x80FF0008, 0x80E4000B, // mad r8.xyz, r10, r8.w, r11
		0x01, 0x80080008, 0x80FF000B,                         // mov r8.w, r11.w
		0x09, 0xE0010003, 0x80E40008, 0xA0E40033,             // dp4 oT3.x, r8, c51
		0x09, 0xE0020003, 0x80E40008, 0xA0E40034,             // dp4 oT3.y, r8, c52
		0x09, 0xE0040003, 0x80E40008, 0xA0E40035,             // dp4 oT3.z, r8, c53
		0x09, 0xE0080003, 0x80E40008, 0xA0E40036,             // dp4 oT3.w, r8, c54
	};

	// The same projection without the normal offset, for models with no normals.
	static constexpr uint32_t PlainEffect[] = {
		0x09, 0xE0010003, 0x80E4000B, 0xA0E40033,             // dp4 oT3.x, r11, c51
		0x09, 0xE0020003, 0x80E4000B, 0xA0E40034,             // dp4 oT3.y, r11, c52
		0x09, 0xE0040003, 0x80E4000B, 0xA0E40035,             // dp4 oT3.z, r11, c53
		0x09, 0xE0080003, 0x80E4000B, 0xA0E40036,             // dp4 oT3.w, r11, c54
	};

	// The matrix goes from object space to the map, so it differs for every model:
	// vsSetWorldMatrix has vsSetTextureTransformFlags upload each stage's again. This
	// runs just before that upload, with the stage in ebx and the transposed matrix on
	// the stack. The flags tell the shadow from the headlight, which uses projected 3.
	static constexpr int TextureTransformUpload_Addr = 0x11357;
	static constexpr int TextureTransformFlags_Addr = 0x55DEE4; // per stage
	inline static SafetyHookMid TextureTransformUpload_hook = {};
	static void TextureTransformUpload_dest(safetyhook::Context& ctx)
	{
		if (ctx.ebx != 3)
			return;

		static constexpr float Zero[16] = {};
		const bool shadow = Module::exe_ptr<uint32_t>(TextureTransformFlags_Addr)[3] == TextureTransform_Projected4;
		if (IDirect3DDevice9* device = Game::D3DDevice())
			device->SetVertexShaderConstantF(ShadowMatrix_Const, shadow ? reinterpret_cast<const float*>(ctx.esp + 4) : Zero, 4);
	}

	inline static bool DepthTextureSupported = false;

	static IDirect3DTexture9* ShadowDepthTexture()
	{
		auto* surface = *Module::exe_ptr<IDirect3DSurface9*>(ShadowDepthSurface_Addr);
		IDirect3DTexture9* texture = nullptr;
		if (surface)
			surface->GetContainer(__uuidof(IDirect3DTexture9), reinterpret_cast<void**>(&texture));
		return texture;
	}

	inline static SafetyHookInline InitShadowProjection_hook = {};
	static void __stdcall InitShadowProjection_dest()
	{
		InitShadowProjection_hook.stdcall();

		IDirect3DDevice9* device = Game::D3DDevice();
		if (!device)
			return;

		IDirect3D9* d3d = nullptr;
		D3DDEVICE_CREATION_PARAMETERS params = {};
		D3DDISPLAYMODE mode = {};
		DepthTextureSupported = SUCCEEDED(device->GetDirect3D(&d3d)) && SUCCEEDED(device->GetCreationParameters(&params))
			&& SUCCEEDED(device->GetDisplayMode(0, &mode))
			&& SUCCEEDED(d3d->CheckDeviceFormat(params.AdapterOrdinal, params.DeviceType, mode.Format,
				D3DUSAGE_DEPTHSTENCIL, D3DRTYPE_TEXTURE, D3DFMT_D24S8));
		if (d3d)
			d3d->Release();

		if (!DepthTextureSupported)
		{
			spdlog::info("RestoreXboxShadows: driver can't sample a D24S8 depth texture, shadow map left unused");
			return;
		}

		IDirect3DTexture9* texture = nullptr;
		IDirect3DSurface9* surface = nullptr;
		if (FAILED(device->CreateTexture(ShadowMapSize, ShadowMapSize, 1, D3DUSAGE_DEPTHSTENCIL, D3DFMT_D24S8,
			D3DPOOL_DEFAULT, &texture, nullptr)) || FAILED(texture->GetSurfaceLevel(0, &surface)))
		{
			if (texture)
				texture->Release();
			DepthTextureSupported = false;
			spdlog::warn("RestoreXboxShadows: couldn't create the shadow map texture");
			return;
		}

		// The surface keeps its texture alive, and the game releases the surface
		// along with its other temporaries.
		texture->Release();

		auto** depth = Module::exe_ptr<IDirect3DSurface9*>(ShadowDepthSurface_Addr);
		if (*depth)
			(*depth)->Release();
		*depth = surface;
	}

	// The console draws the casters with polygon offset on, factor 0.5 and no
	// constant part. SetShadowProjection keeps the same two numbers in variables
	// nothing reads, so every caster lands exactly at its own depth, and anything
	// that both casts and receives, the traffic cars, shadows itself in stripes.
	static constexpr int SetShadowProjection_Addr = 0x22820;
	static constexpr int SetDefaultRenderState_Addr = 0x8880;

	// The traffic cars CarShadowsFromModel draws are several meshes whose seams
	// leave sub-texel cracks, which the map rasterises as dotted lines of light.
	// Drawing the pass without culling lets the far side of a model fill them;
	// the faces nearest the sun still win the depth test. ChangeMatAttribute sets
	// the cull mode per material, from its double sided flag, with the mode in esi.
	static constexpr int ChangeMatAttribute_CullMode_Addr = 0x901B;
	inline static bool InShadowPass = false;

	inline static SafetyHookMid ChangeMatAttribute_CullMode_hook = {};
	static void ChangeMatAttribute_CullMode_dest(safetyhook::Context& ctx)
	{
		if (InShadowPass)
			ctx.esi = D3DCULL_NONE;
	}

	inline static SafetyHookInline SetShadowProjection_hook = {};
	static HRESULT __cdecl SetShadowProjection_dest(void* work, uint32_t flags)
	{
		const HRESULT result = SetShadowProjection_hook.ccall<HRESULT>(work, flags);
		if (Settings::RestoreXboxShadows && DepthTextureSupported)
			if (IDirect3DDevice9* device = Game::D3DDevice())
			{
				device->SetRenderState(D3DRS_SLOPESCALEDEPTHBIAS, std::bit_cast<DWORD>(Settings::ShadowSlopeBias.get()));
				InShadowPass = Settings::CarShadowsFromModel;
				if (InShadowPass)
					device->SetRenderState(D3DRS_CULLMODE, D3DCULL_NONE);
			}
		return result;
	}

	// Called when the shadow pass ends, among other places; nothing else uses a
	// slope bias or draws without culling.
	inline static SafetyHookInline SetDefaultRenderState_hook = {};
	static void __cdecl SetDefaultRenderState_dest()
	{
		// Before the reset, which sets the cull mode through ChangeMatAttribute.
		InShadowPass = false;
		SetDefaultRenderState_hook.ccall();
		if (IDirect3DDevice9* device = Game::D3DDevice())
			device->SetRenderState(D3DRS_SLOPESCALEDEPTHBIAS, 0);
	}

	static constexpr int TextureMode_Addr = 0x49B5FC;      // per stage, 16 bytes apart
	static constexpr int CombinerStage_Addr = 0x49B638;    // per stage, 0x128 bytes apart
	static constexpr int CombinerStage_Size = 0x128;
	static constexpr int TextureColorOp_Addr = 0x49B5E4;
	static constexpr int TextureAlphaOp_Addr = 0x49BD30;
	static constexpr int ConstructShader_Addr = 0x49BC00;
	static constexpr uint32_t Op_Custom = 27;

	inline static bool ShadowBound = false;

	// The car headlight beam is also projected through texture stage 3, and a draw
	// samples one texture per stage, so the shadow map stays unbound on stages whose
	// scene effect flags include the headlight.
	static constexpr int SceneEffectWork_Addr = 0x39F5EC; // pointer to the scene effect event data, flags in its first byte
	static constexpr uint8_t SceneEffect_HeadLight = 8;

	static bool HeadLightOn()
	{
		const uint8_t* work = *Module::exe_ptr<const uint8_t*>(SceneEffectWork_Addr);
		return work && (*work & SceneEffect_HeadLight);
	}

	// The color entry count and second color entry WriteCombiners overwrites. The
	// game's own stage 3 effects never write them, so they keep the shadow's
	// values until put back.
	struct CombinerSave
	{
		uint32_t colorCount, secondIn, secondOut;
	};
	inline static CombinerSave Saved;

	static void RestoreCombiners(uint32_t stage)
	{
		uint8_t* block = Module::exe_ptr<uint8_t>(CombinerStage_Addr) + stage * CombinerStage_Size;
		auto* counts = reinterpret_cast<uint32_t*>(block);
		auto* entries = reinterpret_cast<uint32_t*>(block + 8);
		counts[0] = Saved.colorCount;
		entries[8] = Saved.secondIn;
		entries[9] = Saved.secondOut;
	}

	static constexpr D3DSAMPLERSTATETYPE SamplerStates[] = {
		D3DSAMP_ADDRESSU, D3DSAMP_ADDRESSV, D3DSAMP_BORDERCOLOR, D3DSAMP_MAGFILTER, D3DSAMP_MINFILTER, D3DSAMP_MIPFILTER
	};
	inline static DWORD SavedSamplerStates[std::size(SamplerStates)] = {};

	static void WriteCombiners(uint32_t stage)
	{
		uint8_t* block = Module::exe_ptr<uint8_t>(CombinerStage_Addr) + stage * CombinerStage_Size;
		auto* counts = reinterpret_cast<uint32_t*>(block);
		auto* entries = reinterpret_cast<uint32_t*>(block + 8); // 8 dwords per entry: rgb in, out, alpha in, out, ...

		if (!ShadowBound)
			Saved = { counts[0], entries[8], entries[9] };

		// r1 = c0 + t, r1.a = c0.a + t.a, then r0 *= r1, r0.a kept
		counts[0] = 2;
		counts[1] = 1;
		entries[0] = ((stage + 8) << 8) | 0x01200020;
		entries[1] = 0xD00;
		entries[2] = ((stage + 8) << 8) | 0x11301030;
		entries[3] = 0xD00;
		entries[8] = 0x0C0D0000;
		entries[9] = 0x0C0;

		Module::exe_ptr<uint32_t>(TextureColorOp_Addr)[stage] = Op_Custom;
		Module::exe_ptr<uint32_t>(TextureAlphaOp_Addr)[stage] = Op_Custom;
		*Module::exe_ptr<uint32_t>(TextureMode_Addr + stage * 16) = 1;
		*Module::exe_ptr<uint32_t>(ConstructShader_Addr) = 1;
	}

	inline static SafetyHookMid SetShadow_hook = {};
	static void SetShadow_dest(safetyhook::Context& ctx)
	{
		// The game's own shader builder adds the shadow colour unclamped and loads
		// the map without the divide on ps_1_4, so this only binds it for
		// RebuildPixelShaders to assemble.
		const uint32_t stage = ctx.ebx;
		IDirect3DDevice9* device = Game::D3DDevice();
		if (!Settings::RestoreXboxShadows || !Settings::RestoreXboxShading || !DepthTextureSupported || !device || stage > 3)
			return;

		if (HeadLightOn())
			return;

		IDirect3DTexture9* texture = ShadowDepthTexture();
		if (!texture)
			return;
		device->SetTexture(stage, texture);
		texture->Release();

		// The headlight sets this stage's addressing and filters but not the border
		// colour, so whatever sampler state is left here carries into its draws.
		if (!ShadowBound)
			for (size_t i = 0; i < std::size(SamplerStates); i++)
				device->GetSamplerState(stage, SamplerStates[i], &SavedSamplerStates[i]);

		// Outside the map is lit, as the console's white border colour gives.
		device->SetSamplerState(stage, D3DSAMP_ADDRESSU, D3DTADDRESS_BORDER);
		device->SetSamplerState(stage, D3DSAMP_ADDRESSV, D3DTADDRESS_BORDER);
		device->SetSamplerState(stage, D3DSAMP_BORDERCOLOR, 0xFFFFFFFF);
		device->SetSamplerState(stage, D3DSAMP_MAGFILTER, D3DTEXF_LINEAR);
		device->SetSamplerState(stage, D3DSAMP_MINFILTER, D3DTEXF_LINEAR);
		device->SetSamplerState(stage, D3DSAMP_MIPFILTER, D3DTEXF_NONE);
		device->SetTextureStageState(stage, D3DTSS_TEXTURETRANSFORMFLAGS, D3DTTFF_COUNT4 | D3DTTFF_PROJECTED);

		Module::exe_ptr<uint32_t>(TexCoordSource_Addr)[stage] = TexCoordSource_CameraSpacePosition;
		CallVsSetTextureTransformFlags(stage, TextureTransform_Projected4);

		WriteCombiners(stage);
		ShadowBound = true;

		// The map is square, so a texel is longest along the longer side.
		const float* projection = Module::exe_ptr<float>(ShadowProjectionParams_Addr);
		const float texel = 2.0f * std::max(projection[2], projection[3]) / float(ShadowMapSize);
		const float offset[4] = { 1.0f, 0.0f, 0.0f, Settings::ShadowNormalOffset.get() * texel };
		device->SetVertexShaderConstantF(NormalOffset_Const, offset, 1);
	}

	inline static SafetyHookMid ClrShadow_hook = {};
	static void ClrShadow_dest(safetyhook::Context& ctx)
	{
		if (!ShadowBound)
			return;
		ShadowBound = false;

		// ClrShadow_mb has already unbound the texture and reset the ops and the
		// coordinate source.
		const uint32_t stage = ctx.esi;
		if (IDirect3DDevice9* device = Game::D3DDevice(); device && stage <= 3)
		{
			device->SetTextureStageState(stage, D3DTSS_TEXTURETRANSFORMFLAGS, D3DTTFF_DISABLE);
			for (size_t i = 0; i < std::size(SamplerStates); i++)
				device->SetSamplerState(stage, SamplerStates[i], SavedSamplerStates[i]);
		}
		if (stage <= 3)
		{
			*Module::exe_ptr<uint32_t>(TextureMode_Addr + stage * 16) = 0;
			RestoreCombiners(stage);
		}
		*Module::exe_ptr<uint32_t>(ConstructShader_Addr) = 1;
	}

	// Draws are queued and run later through PutModel, which is where the shadow
	// models under cars can be told apart, by the object id the entry carries.
	// The flag set here gives the draw its own pixel shader in RebuildPixelShaders.
	static constexpr int PutModel_Addr = 0x4700;
	static constexpr int DrawEntry_ObjectId = 0x38;

	inline static SafetyHookInline PutModel_hook = {};
	static void __cdecl PutModel_dest(uint8_t* entry)
	{
		const bool blob = ShadowBound && entry && Settings::CarShadowBlobInShadow < 1.0f
			&& ShadowBlobs::Objects.contains(*reinterpret_cast<uint32_t*>(entry + DrawEntry_ObjectId));
		if (!blob)
		{
			PutModel_hook.ccall(entry);
			return;
		}

		// psSetPixelShader runs for every material and only rebuilds when asked to.
		uint32_t* constructShader = Module::exe_ptr<uint32_t>(ConstructShader_Addr);
		ShadowBlobs::Drawing = true;
		*constructShader = 1;
		PutModel_hook.ccall(entry);
		ShadowBlobs::Drawing = false;
		*constructShader = 1;
	}

	// vs_1_1 instruction slots for one opcode, or -1 for one this doesn't know.
	static int VsSlots(uint32_t opcode, int& operands)
	{
		switch (opcode)
		{
		case 0x00: operands = 0; return 1;  // nop
		case 0x01: case 0x06: case 0x07: case 0x13: case 0x2E:
			operands = 2; return opcode == 0x13 ? 3 : 1; // mov rcp rsq frc mova
		case 0x0E: case 0x0F: operands = 2; return 10;   // exp log
		case 0x10: case 0x4E: case 0x4F: operands = 2; return 1; // lit expp logp
		case 0x02: case 0x03: case 0x05: case 0x08: case 0x09: case 0x0A: case 0x0B: case 0x0C: case 0x0D: case 0x11:
			operands = 3; return 1;  // add sub mul dp3 dp4 min max slt sge dst
		case 0x04: case 0x12: operands = 4; return 1; // mad lrp
		case 0x14: operands = 3; return 4;  // m4x4
		case 0x15: operands = 3; return 3;  // m4x3
		case 0x16: operands = 3; return 4;  // m3x4
		case 0x17: operands = 3; return 3;  // m3x3
		case 0x18: operands = 3; return 2;  // m3x2
		case 0x1F: operands = 2; return 0;  // dcl
		case 0x51: operands = 5; return 0;  // def
		default: return -1;
		}
	}

	inline static SafetyHookMid ShaderCombined_hook = {};
	static void ShaderCombined_dest(safetyhook::Context& ctx)
	{
		if (!Settings::RestoreXboxShadows || !DepthTextureSupported)
			return;

		uint32_t* tokens = Module::exe_ptr<uint32_t>(VsTokenBuffer_Addr);
		size_t end = 0;
		int slots = 0;
		bool hasNormal = false;
		for (size_t i = 1; i < VsTokenBuffer_Size;)
		{
			const uint32_t t = tokens[i];
			if (t == 0x0000FFFF)
			{
				end = i;
				break;
			}
			if ((t & 0xFFFF) == 0xFFFE)
			{
				i += 1 + ((t >> 16) & 0x7FFF);
				continue;
			}
			int operands;
			const int cost = VsSlots(t & 0xFFFF, operands);
			if (cost < 0)
				return;
			slots += cost;

			// Shaders for models without normals never write r10, and reading an
			// unwritten register fails validation.
			const uint32_t opcode = t & 0xFFFF;
			if (operands >= 2 && opcode != 0x1F && opcode != 0x51)
			{
				const uint32_t dst = tokens[i + 1];
				if ((dst & 0x70001800) == 0 && (dst & 0x7FF) == 10)
					hasNormal = true;
			}
			i += 1 + operands;
		}

		const uint32_t* effect = NormalOffsetEffect;
		size_t effectSize = std::size(NormalOffsetEffect);
		if (!hasNormal || slots + NormalOffsetEffect_Slots > VsMaxSlots)
		{
			effect = PlainEffect;
			effectSize = std::size(PlainEffect);
		}

		if (!end || slots + 4 > VsMaxSlots || end + effectSize + 1 > VsTokenBuffer_Size)
			return;

		std::copy(effect, effect + effectSize, tokens + end);
		tokens[end + effectSize] = 0x0000FFFF;
	}

public:
	// Whether the shadow map is restored and drawn this session.
	static bool MapActive()
	{
		return Settings::RestoreXboxShadows && Settings::RestoreXboxShading && DepthTextureSupported;
	}

	std::string_view description() override
	{
		return "RestoreXboxShadows";
	}

	void declare_settings() override
	{
		//Settings::ShadowSlopeBias.hidden(true);
		//Settings::ShadowNormalOffset.hidden(true);
		Settings::ShadowResolution.needs_restart();
	}

	bool apply() override
	{
		ShadowMapSize = Settings::ShadowResolution.get();
		for (int addr : { ShadowDepthWidth_Addr, ShadowDepthHeight_Addr, ShadowColorWidth_Addr, ShadowColorHeight_Addr, ShadowViewportSize_Addr })
			Memory::VP::Patch(Module::exe_ptr<uint32_t>(addr), uint32_t(ShadowMapSize));

		// Light space -1..1 to 0..1 with the half texel offset, and depth left 0..1.
		Memory::VP::Patch(Module::exe_ptr<float>(ShadowBias_ScaleX_Addr), 0.5f);
		Memory::VP::Patch(Module::exe_ptr<float>(ShadowBias_ScaleY_Addr), -0.5f);
		Memory::VP::Patch(Module::exe_ptr<float>(ShadowBias_ScaleZ_Addr), 1.0f);
		Memory::VP::Patch(Module::exe_ptr<float>(ShadowBias_OffsetX_Addr), 0.5f + 0.5f / float(ShadowMapSize));
		Memory::VP::Patch(Module::exe_ptr<float>(ShadowBias_OffsetY_Addr), 0.5f + 0.5f / float(ShadowMapSize));

		VsSetTextureTransformFlags_Ptr = reinterpret_cast<uintptr_t>(Module::exe_ptr(VsSetTextureTransformFlags_Addr));

		InitShadowProjection_hook = safetyhook::create_inline(Module::exe_ptr(InitShadowProjection_Addr), InitShadowProjection_dest);
		SetShadow_hook = safetyhook::create_mid(Module::exe_ptr(SetShadow_End_Addr), SetShadow_dest);
		ClrShadow_hook = safetyhook::create_mid(Module::exe_ptr(ClrShadow_End_Addr), ClrShadow_dest);
		TextureTransformUpload_hook = safetyhook::create_mid(Module::exe_ptr(TextureTransformUpload_Addr), TextureTransformUpload_dest);
		ShaderCombined_hook = safetyhook::create_mid(Module::exe_ptr(ShaderCombined_Addr), ShaderCombined_dest);
		SetShadowProjection_hook = safetyhook::create_inline(Module::exe_ptr(SetShadowProjection_Addr), SetShadowProjection_dest);
		SetDefaultRenderState_hook = safetyhook::create_inline(Module::exe_ptr(SetDefaultRenderState_Addr), SetDefaultRenderState_dest);
		PutModel_hook = safetyhook::create_inline(Module::exe_ptr(PutModel_Addr), PutModel_dest);
		ChangeMatAttribute_CullMode_hook = safetyhook::create_mid(Module::exe_ptr(ChangeMatAttribute_CullMode_Addr), ChangeMatAttribute_CullMode_dest);

		return InitShadowProjection_hook && SetShadow_hook && ClrShadow_hook && TextureTransformUpload_hook && ShaderCombined_hook
			&& SetShadowProjection_hook && SetDefaultRenderState_hook && PutModel_hook && ChangeMatAttribute_CullMode_hook;
	}

	static RestoreXboxShadows instance;
};
RestoreXboxShadows RestoreXboxShadows::instance;

// Traffic and rival cars cast into the shadow map from a stand-in model, a rough
// hull narrower than the car with no wheels, drawn 1.1 times its size. A car
// receiving the shadow then compares its real surface against that hull's depth,
// which runs a few centimetres in or out of it, so it shadows itself in bands no
// bias can remove, and the wheels cast nothing. This draws the car's own body,
// tyres and trailer into the map instead, the same models with the same matrices
// as DispOthcarLod1 uses to display it.
inline uintptr_t OthcarShadow_Ptr = 0;
inline uintptr_t DispOthcarBodyTires_Ptr = 0;
inline uintptr_t DispOthcarContainerTires_Ptr = 0;
inline uintptr_t DispOthcarBodyParts_Ptr = 0;

static __declspec(naked) void CallOthcarShadow(void* /*car*/)
{
	__asm
	{
		mov  eax, [esp + 4]
		mov  ecx, OthcarShadow_Ptr
		jmp  ecx
	}
}

static __declspec(naked) void CallDispOthcarBodyTires(void* /*car*/, void* /*body*/)
{
	__asm
	{
		push esi
		mov  eax, [esp + 8]
		mov  esi, [esp + 12]
		mov  ecx, DispOthcarBodyTires_Ptr
		call ecx
		pop  esi
		ret
	}
}

// The parts attached to the body, such as a lorry's roof; car in ebx, body in edi.
static __declspec(naked) void CallDispOthcarBodyParts(void* /*car*/, void* /*body*/)
{
	__asm
	{
		push ebx
		push edi
		mov  ebx, [esp + 12]
		mov  edi, [esp + 16]
		mov  ecx, DispOthcarBodyParts_Ptr
		call ecx
		pop  edi
		pop  ebx
		ret
	}
}

// Returns a float on the x87 stack that no caller reads.
static __declspec(naked) void CallDispOthcarContainerTires(void* /*car*/, void* /*cont*/)
{
	__asm
	{
		push esi
		mov  eax, [esp + 8]
		mov  esi, [esp + 12]
		mov  ecx, DispOthcarContainerTires_Ptr
		call ecx
		fstp st(0)
		pop  esi
		ret
	}
}

namespace CarModelShadow
{
	// GameOthCar_Shadow's call to OthcarShadow, car in eax, made with the car's
	// base matrix scaled by 1.1 on the stack.
	constexpr int OthcarShadow_Call_Addr = 0xADBAF;
	constexpr int OthcarShadow_Addr = 0xAD380;
	constexpr int DispOthcarBodyTires_Addr = 0xAD530;
	constexpr int DispOthcarContainerTires_Addr = 0xAD8F0;
	constexpr int DispOthcarBodyParts_Addr = 0xAD720;
	constexpr float StandInScale = 1.1f;

	constexpr int GetOthcarInfoTable_Addr = 0x866C0;
	constexpr int MxPushMatrix_Addr = 0x9EF0;
	constexpr int MxPushMultiMatrix_Addr = 0x9FD0;
	constexpr int MxMultiMatrix_Addr = 0xA220;
	constexpr int MxScale_Addr = 0xA360;

	// DispOthcar_DrawModel_mb and the body parts queue their models for after
	// the scene unless the car is an opaque ghost, when they draw them straight
	// away, as everything in the shadow pass is drawn.
	constexpr int IsGhostCar_Addr = 0x442038;
	constexpr int GhostTransparentFlag_Addr = 0x442040;

	constexpr int Body_Model = 0;
	constexpr int Cont_Model = 0;

	inline void __cdecl Dest(EVWORK_CAR* car)
	{
		if (!Settings::CarShadowsFromModel)
		{
			CallOthcarShadow(car);
			return;
		}

		auto getInfo = Module::fn_ptr<uint8_t* (__cdecl*)(int)>(GetOthcarInfoTable_Addr);
		auto mxPushMatrix = Module::fn_ptr<void(__cdecl*)()>(MxPushMatrix_Addr);
		auto mxPushMultiMatrix = Module::fn_ptr<void(__cdecl*)(const D3DMATRIX*)>(MxPushMultiMatrix_Addr);
		auto mxMultiMatrix = Module::fn_ptr<void(__cdecl*)(const D3DMATRIX*)>(MxMultiMatrix_Addr);
		auto mxScale = Module::fn_ptr<void(__cdecl*)(float, float, float)>(MxScale_Addr);

		uint8_t* info = getInfo(car->car_kind_11);
		auto* carModel = info ? *reinterpret_cast<uint8_t**>(info) : nullptr;
		auto* lod0 = carModel ? *reinterpret_cast<uint8_t**>(carModel) : nullptr;
		auto* body = lod0 ? reinterpret_cast<uint8_t**>(lod0)[0] : nullptr;
		if (!body)
		{
			CallOthcarShadow(car);
			return;
		}
		auto* cont = reinterpret_cast<uint8_t**>(lod0)[1];

		mxScale(1.0f / StandInScale, 1.0f / StandInScale, 1.0f / StandInScale);

		uint32_t* isGhost = Module::exe_ptr<uint32_t>(IsGhostCar_Addr);
		uint32_t* ghostTransparent = Module::exe_ptr<uint32_t>(GhostTransparentFlag_Addr);
		const uint32_t savedGhost = *isGhost;
		const uint32_t savedTransparent = *ghostTransparent;
		*isGhost = 1;
		*ghostTransparent = 0;

		mxPushMultiMatrix(&car->matrix_F0);
		Game::DrawObject_Internal(*reinterpret_cast<int*>(body + Body_Model), 1, nullptr, 0, -1, 0);
		CallDispOthcarBodyParts(car, body);
		Game::mxPopMatrix();

		CallDispOthcarBodyTires(car, body);
		if (cont)
		{
			mxPushMatrix();
			mxMultiMatrix(&car->mtx_C90);
			Game::DrawObject_Internal(*reinterpret_cast<int*>(cont + Cont_Model), 1, nullptr, 0, -1, 0);
			CallDispOthcarContainerTires(car, cont);
			Game::mxPopMatrix();
		}

		*isGhost = savedGhost;
		*ghostTransparent = savedTransparent;
	}
}

static void __cdecl CarModelShadowDest(EVWORK_CAR* car)
{
	CarModelShadow::Dest(car);
}

// The player car shadows itself and the scene with stencil volumes built from a
// low detail model, and has no shadow map caster. With the map restored it is
// drawn into the map instead, by the same DispCarModel_Common that displays it,
// called with the base matrix DispPlCar uses, and the volumes are skipped.
namespace PlayerCarShadow
{
	// GamePlCar's event descriptor: init, ctrl, disp, then this empty shadow slot.
	constexpr int GamePlCar_ShadowSlot_Addr = 0x19C17C;
	constexpr int DispCarModel_Common_Addr = 0x69600;
	constexpr int DrawShadowVolumeStencil_Addr = 0x22550;
	constexpr int DrawShadowVolumeColor_Addr = 0x22740;
	constexpr int DrawShadowVolumeStencil_Call1_Addr = 0x697E9;
	constexpr int DrawShadowVolumeStencil_Call2_Addr = 0x698C6;
	constexpr int DrawShadowVolumeColor_Call_Addr = 0x698D9;

	inline bool Enabled()
	{
		return Settings::CarShadowsFromModelPlayer && RestoreXboxShadows::MapActive();
	}

	inline void __cdecl Shadow(EVWORK_CAR* car)
	{
		if (!car || !Enabled())
			return;

		// It also steps the retractable headlight animation, kept in field_2FC with
		// its state in flags_4, which has to advance once a frame.
		const auto savedFlags = car->flags_4;
		const auto savedLampAngle = car->field_2FC;

		auto dispCarModel = Module::fn_ptr<void(__cdecl*)(EVWORK_CAR*, int, int)>(DispCarModel_Common_Addr);
		ShadowBlobs::CasterPass = true;
		Game::mxPushLoadMatrix(&car->matrix_B0);
		dispCarModel(car, car->car_kind_11, 0);
		Game::mxPopMatrix();
		ShadowBlobs::CasterPass = false;

		car->flags_4 = savedFlags;
		car->field_2FC = savedLampAngle;
	}

	inline void __cdecl DrawVolumeStencil(void* work, void* lightDirection)
	{
		if (!Enabled())
			Module::fn_ptr<void(__cdecl*)(void*, void*)>(DrawShadowVolumeStencil_Addr)(work, lightDirection);
	}

	inline void __cdecl DrawVolumeColor(void* work)
	{
		if (!Enabled())
			Module::fn_ptr<void(__cdecl*)(void*)>(DrawShadowVolumeColor_Addr)(work);
	}
}

// Replaces the call to OthcarShadow, which takes the car in eax.
static __declspec(naked) void CarModelShadowThunk()
{
	__asm
	{
		push eax
		call CarModelShadowDest
		add  esp, 4
		ret
	}
}

class CarShadowsFromModel : public Hook
{
public:
	std::string_view description() override
	{
		return "CarShadowsFromModel";
	}

	bool apply() override
	{
		OthcarShadow_Ptr = reinterpret_cast<uintptr_t>(Module::exe_ptr(CarModelShadow::OthcarShadow_Addr));
		DispOthcarBodyTires_Ptr = reinterpret_cast<uintptr_t>(Module::exe_ptr(CarModelShadow::DispOthcarBodyTires_Addr));
		DispOthcarContainerTires_Ptr = reinterpret_cast<uintptr_t>(Module::exe_ptr(CarModelShadow::DispOthcarContainerTires_Addr));
		DispOthcarBodyParts_Ptr = reinterpret_cast<uintptr_t>(Module::exe_ptr(CarModelShadow::DispOthcarBodyParts_Addr));
		Memory::VP::InjectHook(Module::exe_ptr(CarModelShadow::OthcarShadow_Call_Addr), CarModelShadowThunk, Memory::HookType::Call);

		auto* slot = Module::exe_ptr<uintptr_t>(PlayerCarShadow::GamePlCar_ShadowSlot_Addr);
		if (*slot != 0)
		{
			spdlog::warn("CarShadowsFromModel: player car shadow slot already in use, player car keeps its stencil shadow");
			return true;
		}
		Memory::VP::Patch(slot, reinterpret_cast<uintptr_t>(&PlayerCarShadow::Shadow));
		Memory::VP::InjectHook(Module::exe_ptr(PlayerCarShadow::DrawShadowVolumeStencil_Call1_Addr), PlayerCarShadow::DrawVolumeStencil, Memory::HookType::Call);
		Memory::VP::InjectHook(Module::exe_ptr(PlayerCarShadow::DrawShadowVolumeStencil_Call2_Addr), PlayerCarShadow::DrawVolumeStencil, Memory::HookType::Call);
		Memory::VP::InjectHook(Module::exe_ptr(PlayerCarShadow::DrawShadowVolumeColor_Call_Addr), PlayerCarShadow::DrawVolumeColor, Memory::HookType::Call);
		return true;
	}

	static CarShadowsFromModel instance;
};
CarShadowsFromModel CarShadowsFromModel::instance;

// Restores the console sky glow, which PC port mostly included but was disabled
// in the code due to various issues.
//
// The effect blooms pixels whose framebuffer alpha beats a per stage baseline,
// alpha being an HDR exposure of 0 to 4.0 rather than opacity. vsSetMaterial
// turns a material's intensity into that exposure, clamp(((intensity + 1) * 0.25)
// * glow_param[1] * 255), so an ordinary material at intensity 0 gives 63, and
// g_GlowParamTable sets the baseline to match.
//
// Five separate things had to be fixed for this to work properly, plus two
// more for quality:
class RestoreSkyGlow : public Hook
{
	// SkyGlowStyle values
	enum class GlowStyle
	{
		Disabled,
		C2COnly,
		XboxOnOutRun2,
		XboxOnAll
	};
	// (1) The exposure reaches pixel shader constant c7 alpha, but nothing reads
	// it. Games pixel shaders are assembled by concatenating ps_1_1 snippets looked
	// up by combiner encoding, and entry for the HDR alpha op holds an empty snippet 
	// on PC, so alpha keeps whatever the texture stages left: opaque scenery writes 255 
	// where it should write 63 and the whole stage blooms.
	//
	// A key names an NV2A sum, (b3 * b2) + (b1 * b0), where 0x10 is zero, 0x30 one,
	// 0x14 v0, 0x18 to 0x1B t0 to t3, 0x1C r0, and 0x11 and 0x12 the stage's two
	// constants. SetHDRPostProcessCombiner picks by the draw's alpha reference:
	// 0x1C301010 below 0x80, which is r0 alone and so leaves alpha untouched, and
	// 0x10101230 at 0x80 and above, the second constant on its own. Only the second
	// is the exposure write, so only its entry is redirected and draws that keep
	// their own alpha are unaffected.
	//
	// Its key2 of 0x4C00 carries the one flag nibble set anywhere in either table,
	// AB_CD_MUX, making the result (r0.a >= 0.5) ? exposure : 0 rather than the
	// exposure everywhere. cnd is the same test, its -r0.a below half clamping to 0
	// at the output. Scaling by r0.a instead would starve any material whose
	// texture alpha is a mask rather than a cutout: car paint keeps its reflection
	// mask there, and the extract weighs colour by alpha, so a sunlit roof would
	// fall short of the glow.
	static constexpr int AlphaOpTable_ps11_Entry0Snippet = 0x21F248;
	static constexpr int AlphaOpTable_ps14_Entry0Snippet = 0x21F2B8;

	// Alpha shader snippet for ps_1_1
	static inline const uint32_t Snippet_ps11[] = {
		0xFFFF0101, // not copied
		0x00000050, // cnd
		0x80080000, // r0.a
		0x80FF0000, // r0.a
		0xA0FF0007, // c7.a
		0x81FF0000, // -r0.a
		0x0000FFFF, // end
	};
	// Alpha shader snippet for ps_1_4
	static inline const uint32_t Snippet_ps14[] = {
		0xFFFF0104,
		0x00000050, // cnd
		0x80080004, // r4.a
		0x80FF0004, // r4.a
		0xA0FF0007, // c7.a
		0x81FF0004, // -r4.a
		0x0000FFFF,
	};

	// (2) InitRender leaves the alpha test on with D3DCMP_GREATEREQUAL and the
	// opaque class carries a reference of 128. That works while alpha holds texture
	// alpha, opaque texels being 255, but no exposure can reach it, so every opaque
	// draw would fail and vanish.
	//
	// Only the copy psSetPixelShader reasserts is lowered. The 128 in
	// SetDefaultAlphaState is also what SetHDRPostProcessCombiner tests to choose
	// the alpha op, and below 0x80 it installs the no-op, reverting the effect.
	// ApplyAlphaRenderState sets the device reference and picks the op from that
	// same value, then psSetPixelShader runs per material and leaves 1 for the draw.
	static constexpr int AlphaRefCompare_Imm = 0xB027;
	static constexpr int AlphaRefReassert_Imm = 0xB039;

	// (2b) The console uses one reference for every HDR draw, s_HdrState[4], left
	// at 1 by SetHDRPostProcessCombiner, which is what the immediates above now
	// hold. One value serves because its alpha op is a MUX: alpha comes out as the
	// material's exposure or as 0, so 1 always cuts at half texture alpha. A draw
	// carrying the op has its reference set to half its exposure per draw, which
	// cuts in the same place.
	static constexpr int PsSetPixelShader_Addr = 0xAF80;
	static constexpr int HdrState_Addr = 0x49BC04;
	static constexpr int ReqPresetPs_Addr = 0x49BC20;
	static constexpr int VsSetMaterial_Exposure_Addr = 0x10F4F;

	// (2c) byte_95AEF4 is bit 8 of a material's first texture attribute, set per
	// material by SetMaterialStructure to mark one that needs its real alpha.
	// psSetPixelShader passes it to ConstructPixelShaderProgram, which then skips
	// stage 4 and emits no exposure op, and picks s_HdrState[1] over [2] for
	// D3DRS_COLORWRITEENABLE, the same mask with the alpha bit cleared. Neither is
	// in the Xbox build, which calls its shader builder with no argument at all
	// and always uses the mask with alpha.
	//
	// The guard covers a case that cannot arise. It stops a blended draw having
	// its alpha replaced by an exposure the blender would then use as srcA, but a
	// blended draw is alpha class 1, and SetHDRPostProcessCombiner gives an HDR
	// enable of 0 the no-op alpha op regardless. Only class 0 carries the exposure
	// op, and class 0 has blending off.
	//
	// What it costs is every material with alpha in its texture, cutouts as well
	// as blends. A hatched road verge is a cutout, so it writes no exposure and
	// shows whatever is behind it, which against sky is the sky's own exposure.
	static constexpr int MaterialKeepsAlpha_Addr = 0x8F56;

	// ConstructPixelShaderProgram's output: the per entry alpha op keys, their
	// second words, and the entry count in the low nibble of the last.
	static constexpr int PsdAlphaOp_Addr = 0x49BC28;
	static constexpr int PsdAlphaOp2_Addr = 0x49BC9C;
	static constexpr int PsdCount_Addr = 0x49BD14;
	static constexpr uint32_t MaxCombinerEntries = 9;

	// The combiner encoding whose table entry is redirected above, so finding it
	// among the emitted entries is what says this shader writes the exposure.
	static constexpr uint32_t ExposureAlphaOp = 0x10101230;
	static constexpr uint32_t ExposureAlphaOp2 = 0x4C00;

	// The exposure op only reaches a shader if ConstructPixelShaderProgram emitted
	// stage 4 carrying it, and three separate things stop that. byte_95AEF4, bit 8
	// of the material's first texture attribute, makes it skip stage 4 outright,
	// which is how a material keeps real alpha for blending. A reference below
	// 0x80 makes SetHDRPostProcessCombiner put the no-op op there instead. And a
	// material whose earlier stages fill all nine entries never reaches stage 4 at
	// all. The emitted list is the one place all three show up, and is what
	// BuildPixelShaderFromCombiners_mb keys its own snippet lookup on.
	static bool ShaderWritesExposure()
	{
		const uint32_t count = *Module::exe_ptr<uint32_t>(PsdCount_Addr) & 0xF;
		const uint32_t* alphaOp = Module::exe_ptr<uint32_t>(PsdAlphaOp_Addr);
		const uint32_t* alphaOp2 = Module::exe_ptr<uint32_t>(PsdAlphaOp2_Addr);

		for (uint32_t i = 0; i < count && i < MaxCombinerEntries; i++)
		{
			if (alphaOp[i] == ExposureAlphaOp && alphaOp2[i] == ExposureAlphaOp2)
				return true;
		}

		return false;
	}

	// The exposure varies per material, captured here for the per draw reference.
	inline static uint32_t MaterialExposure = 1;

	inline static SafetyHookMid Exposure_hook = {};
	static void Exposure_dest(safetyhook::Context& ctx)
	{
		// __ftol2 has just returned it; the game clamps over the next few
		// instructions, with unsigned compares, so a negative conversion lands
		// at 255 rather than 1.
		uint32_t exposure = ctx.eax;
		if (exposure < 1)
			exposure = 1;
		if (exposure > 255)
			exposure = 255;

		MaterialExposure = exposure;
	}

	inline static SafetyHookInline PsSetPixelShader_hook = {};
	static int __stdcall PsSetPixelShader_dest()
	{
		const int result = PsSetPixelShader_hook.stdcall<int>();

		// A preset shader is not built from the combiner tables, so st_psd does not
		// describe it and the patched immediate never applied to it either. The
		// game gives it s_HdrState[3], 8 for the blended class, and overriding
		// that would drop everything below half alpha.
		if (*Module::exe_ptr<uint32_t>(ReqPresetPs_Addr) != 0)
			return result;

		// Zero means the game left the reference alone, so nothing here should
		// touch it either.
		if (*Module::exe_ptr<uint32_t>(HdrState_Addr) == 0)
			return result;

		// A shader without the op keeps the reference the game left it, which the
		// immediates above have already put where the console holds it.
		if (!ShaderWritesExposure())
			return result;

		// Half the exposure, putting the cut where the console's MUX had it.
		DWORD alphaRef = MaterialExposure / 2;
		if (alphaRef < 1)
			alphaRef = 1;

		if (IDirect3DDevice9* device = Game::D3DDevice())
			device->SetRenderState(D3DRS_ALPHAREF, alphaRef);

		return result;
	}

	// (3) D3D9 blends alpha with the colour factors, so the sky's exposure lands as
	// srcA*srcA + dstA*(1 - srcA) instead of srcA.
	//
	// Seeding the frame clear colour with that exposure, E = 0.25 * glow_param[0], 
	// makes that E*E + E*(1 - E), which is E, the blend's fixed point, so it comes 
	// out with right value without needing to override blend modes.
	//
	// Consoles seem to reach E by never clearing alpha and letting it settle across
	// frames, which the DISCARD swap chain used on PC can't do. E also suits pixels 
	// no sky covers: Sky_Disp draws with depth off and transparent scenery writes RGB 
	// only, so on Alaska, which has no skyId0 and shows black, a 0 clear would previously
	// leave a hard edge on surfaces that intersect empty sky parts.
	static constexpr int ClearBuffer_Addr = 0xEC70;
	static constexpr int BackColor_Addr = 0x49BD5C;
	static constexpr int GlowParam0_Addr = 0x4A8C18;

	// (4b) InitFilter tests g_GlowEnabled once at game_init around the whole of the
	// one time setup: the pixel shaders, and scaling vtx_glow2glow_base by
	// g_ScreenMultiplyX and Y. Nothing repeats either, so booting with the effect
	// off left the composite quad at its authored 640x480 and switching it on later
	// drew the glow into that corner with no shaders bound.
	//
	// Dropping the test runs the setup either way, leaving the flag to SceneControl
	// as the per frame switch. D3D_GlowInit_mb tests it itself, so the render
	// targets are still only allocated once the effect is on.
	static constexpr int InitFilter_EnabledCheck_Addr = 0x14CE7;

	// (4) Flag for enabling the glow effect - always set to 0 on PC.
	// (the launcher exe did include a setting for the glow that was hidden, devs
	// likely intended to add an option for it, but guess they ran out of time
	// to implement it fully - to be fair it took us over 2 years to fix too :P)
	static constexpr int GlowEnabled_Addr = 0x55AF09;

	// Addresses for glow texture sizes
	static constexpr int GlowInit_Addr = 0x14C00;
	static constexpr int GlowInit_WidthImm[] = { 0x14C22, 0x14C45, 0x14C69 };
	static constexpr int GlowInit_HeightImm[] = { 0x14C1D, 0x14C40, 0x14C64 };

	// Extract and blur passes both draw a quad spanning 0,0 to the target size,
	// so also have to be updated with the proper texture size.
	static constexpr int ExtractQuad_XY[] = { 0x2236CC, 0x2236EC, 0x223704, 0x223708 };
	static constexpr int BlurQuad_XY[] = { 0x223754, 0x22378C, 0x2237BC, 0x2237C0 };

	// (5) MakeReduceBuff copies the back buffer into the glow buffer with a single
	// StretchRect. Bilinear samples 2x2, so reducing by 4x reads only four of every
	// sixteen pixels, and building edges alias and crawl. Two 2x steps sample all of
	// them, bilinear being an exact box filter at exactly half, and the extra
	// averaging adds the softness the small buffer is meant to provide. Only worth
	// doing when the reduction is more than 2x.
	static constexpr int MakeReduceBuff_Addr = 0x14E50;
	static constexpr int GlowRelease_Addr = 0x14C80;
	static constexpr int RenderCfgGlow_Addr = 0x39FCD5; // tested as (x & 3) == 2
	static constexpr int Step1Tex_Addr = 0x4A8C14;
	static constexpr int LatestTex_Addr = 0x4A8C08;
	static constexpr int GlowAmount_Addr = 0x4A8C40; // glow_param.amount_28

	inline static IDirect3DTexture9* ReduceHalf = nullptr;

	inline static SafetyHookInline MakeReduceBuff_hook = {};
	static void __stdcall MakeReduceBuff_dest()
	{
		// Checked here rather than in apply so the setting can be changed while the
		// game runs.
		if (!Settings::SkyGlowTwoStep || !ReduceHalf)
		{
			MakeReduceBuff_hook.stdcall();
			return;
		}

		// The conditions the original reduces under.
		if ((*Module::exe_ptr<uint8_t>(RenderCfgGlow_Addr) & 3) != 2)
			return;
		if (*Module::exe_ptr<int>(GlowAmount_Addr) == 0)
			return;

		IDirect3DDevice9* device = Game::D3DDevice();
		IDirect3DTexture9* step1 = *Module::exe_ptr<IDirect3DTexture9*>(Step1Tex_Addr);
		if (!device || !step1)
			return;

		IDirect3DSurface9* back = nullptr;
		IDirect3DSurface9* half = nullptr;
		IDirect3DSurface9* target = nullptr;

		if (SUCCEEDED(device->GetBackBuffer(0, 0, D3DBACKBUFFER_TYPE_MONO, &back))
			&& SUCCEEDED(ReduceHalf->GetSurfaceLevel(0, &half))
			&& SUCCEEDED(step1->GetSurfaceLevel(0, &target)))
		{
			device->StretchRect(back, nullptr, half, nullptr, D3DTEXF_LINEAR);
			device->StretchRect(half, nullptr, target, nullptr, D3DTEXF_LINEAR);

			*Module::exe_ptr<IDirect3DTexture9*>(LatestTex_Addr) = step1;
		}

		if (target)
			target->Release();
		if (half)
			half->Release();
		if (back)
			back->Release();
	}

	// The intermediate is D3DPOOL_DEFAULT, so it has to be gone before a device
	// reset. D3D_GlowRelease_mb is where the game drops its own glow targets.
	inline static SafetyHookInline GlowRelease_hook = {};
	static void __stdcall GlowRelease_dest()
	{
		if (ReduceHalf)
		{
			ReduceHalf->Release();
			ReduceHalf = nullptr;
		}
		ReleaseXboxGlow();
		ReleaseGlowStrength();

		GlowRelease_hook.stdcall();
	}

	// (6) BlurGlowImage offsets its taps by `glow_param[11] / screen width` in texture
	// coordinates, growing by glow_param[12] each pass. Dividing by the live width
	// pins the blur to a fixed count of screen pixels, which covered most of the
	// picture at 640 across and is almost nothing at 3840: the offset stays 0.1
	// buffer texels either way, but the buffer is six times wider so the blur spans
	// six times less of the image, and four taps inside one texel leave bilinear
	// nothing to average.
	// Scaling both by width / 640 holds the texture coordinate offset constant, the 
	// proportion the console blurred at.
	static constexpr int BlurGlowImage_Addr = 0x15630;
	static constexpr int BlurOffset_Addr = 0x4A8C44;     // glow_param[11]
	static constexpr int BlurOffsetStep_Addr = 0x4A8C48; // glow_param[12]

	inline static SafetyHookInline BlurGlowImage_hook = {};
	static void __stdcall BlurGlowImage_dest()
	{
		float* offset = Module::exe_ptr<float>(BlurOffset_Addr);
		float* step = Module::exe_ptr<float>(BlurOffsetStep_Addr);

		const float scale = Game::screen_resolution->x / Game::original_resolution.x;
		const float prevOffset = *offset;
		const float prevStep = *step;

		*offset = prevOffset * scale;
		*step = prevStep * scale;

		BlurGlowImage_hook.stdcall();

		*offset = prevOffset;
		*step = prevStep;
	}

	inline static SafetyHookInline GlowInit_hook = {};
	static void __stdcall GlowInit_dest()
	{
		const int factor = Settings::SkyGlowFactor.get();

		// Sized here rather than in apply because the render resolution is only
		// known once the game has read its config.
		int w = int(Game::screen_resolution->x) / factor;
		int h = int(Game::screen_resolution->y) / factor;

		// Floor at the size the console ran, so a small window still leaves the blur
		// room to work in.
		if (w < 160)
			w = 160;
		if (h < 120)
			h = 120;

		for (int addr : GlowInit_WidthImm)
			Memory::VP::Patch(Module::exe_ptr<uint32_t>(addr), uint32_t(w));
		for (int addr : GlowInit_HeightImm)
			Memory::VP::Patch(Module::exe_ptr<uint32_t>(addr), uint32_t(h));

		for (const int* quad : { ExtractQuad_XY, BlurQuad_XY })
		{
			Memory::VP::Patch(Module::exe_ptr<float>(quad[0]), float(w));
			Memory::VP::Patch(Module::exe_ptr<float>(quad[1]), float(h));
			Memory::VP::Patch(Module::exe_ptr<float>(quad[2]), float(w));
			Memory::VP::Patch(Module::exe_ptr<float>(quad[3]), float(h));
		}

		spdlog::info("RestoreSkyGlow: glow buffers sized {}x{}", w, h);

		GlowInit_hook.stdcall();

		// Halfway stage for the reduce, so neither StretchRect does more than a 2x.
		// This runs again after a device reset, so drop any previous one first.
		if (ReduceHalf)
		{
			ReduceHalf->Release();
			ReduceHalf = nullptr;
		}

		if (Settings::SkyGlowFactor.get() > 2)
		{
			if (IDirect3DDevice9* device = Game::D3DDevice())
			{
				uint32_t halfW = uint32_t(Game::screen_resolution->x) / 2;
				uint32_t halfH = uint32_t(Game::screen_resolution->y) / 2;

				if (FAILED(device->CreateTexture(halfW, halfH, 1, D3DUSAGE_RENDERTARGET,
					D3DFMT_A8R8G8B8, D3DPOOL_DEFAULT, &ReduceHalf, nullptr)))
				{
					ReduceHalf = nullptr;
					spdlog::warn("RestoreSkyGlow: reduce intermediate failed, glow will alias at edges");
				}
			}
		}
	}

	// (7) SkyGlowStyle: the Xbox / original arcade OutRun 2 glow.
	//
	// The glow above only blooms what a material flags through frame alpha. The
	// OutRun 2 stages never flag anything (their sky writes the plain exposure the
	// baseline is set to), so they get no glow at all, while the Xbox OutRun 2 and
	// the 2003 arcade bloom every bright pixel there. Those games ignore alpha:
	//  - shrink the frame (here: the buffer MakeReduceBuff just filled),
	//  - keep saturate(colour - threshold colour), the threshold being high enough
	//    that only the brightest few per cent survive,
	//  - blur N times with a 4-tap diagonal average that is ADDED onto the other
	//    buffer of a ping-pong pair, so the glow builds up pass by pass, the tap
	//    distance d growing each pass (d += e, e += step),
	//  - add the result onto the frame.
	// The per-stage numbers are already in the game: C2C carries the arcade SP glow
	// table, whose OutRun 2 course rows hold the Xbox threshold colour (fields 7-9),
	// pass count (10) and blur steps (11, 12). Nothing here is tuned by hand.
	static constexpr int DispGlowFilter_Addr = 0x14F00;
	static constexpr int GlowParamTable_Addr = 0x222528; // rows of 17 dwords, first 15 = OutRun 2 course
	static constexpr int GlowParamTable_OR2Rows = 15;
	static constexpr int GlowParamTable_Rows = 66;       // the game picks row (stage glow id % 66)
	static constexpr int GlowFadeTarget_Addr = 0x2280C0; // value fields 2 and 6 are faded towards between stages
	static constexpr int GlowRowSize = 0x44;

	inline static IDirect3DTexture9* XboxGlowTex[2] = {};
	inline static IDirect3DStateBlock9* XboxGlowState = nullptr;
	inline static UINT XboxGlowW = 0, XboxGlowH = 0;

	static void ReleaseXboxGlow()
	{
		for (auto*& t : XboxGlowTex)
		{
			if (t)
				t->Release();
			t = nullptr;
		}
		if (XboxGlowState)
			XboxGlowState->Release();
		XboxGlowState = nullptr;
		XboxGlowW = XboxGlowH = 0;
	}

	// Index of the table row the live parameters came from (fields 7-12 are copied
	// unchanged; only 2 and 6 fade), searching the first `rows` rows, or -1.
	static int XboxGlowRow(int rows = GlowParamTable_OR2Rows)
	{
		const uint8_t* live = Module::exe_ptr<uint8_t>(GlowParam0_Addr);
		const uint8_t* table = Module::exe_ptr<uint8_t>(GlowParamTable_Addr);
		for (int i = 0; i < rows; i++)
			if (memcmp(live + 7 * 4, table + i * GlowRowSize + 7 * 4, 6 * 4) == 0)
				return i;
		return -1;
	}

	// Every stage runs on its own row of the table, as the arcade SP glow block holds
	// the same fields for the SP/C2C stages (threshold colour 7-9, passes 10, blur
	// 11-12). Their thresholds are often lower or per channel (Palm Beach SP: blue
	// 0.75), so those stages bloom more; a row whose threshold is 1.0 or whose pass
	// count is 0 has no Xbox-style glow, as on the console.

	struct XboxGlowVertex
	{
		float x, y, z, rhw;
		float uv[4][2];
	};

	// Full-target quad; texcoord set n is offset by (du[n], dv[n]).
	static void XboxGlowQuad(IDirect3DDevice9* device, float w, float h, const float du[4], const float dv[4])
	{
		XboxGlowVertex v[4];
		const float pos[4][2] = { { 0, 0 }, { 1, 0 }, { 0, 1 }, { 1, 1 } };
		for (int i = 0; i < 4; i++)
		{
			v[i].x = pos[i][0] * w - 0.5f;
			v[i].y = pos[i][1] * h - 0.5f;
			v[i].z = 0.0f;
			v[i].rhw = 1.0f;
			for (int n = 0; n < 4; n++)
			{
				v[i].uv[n][0] = pos[i][0] + du[n];
				v[i].uv[n][1] = pos[i][1] + dv[n];
			}
		}
		device->DrawPrimitiveUP(D3DPT_TRIANGLESTRIP, 2, v, sizeof(XboxGlowVertex));
	}

	static void XboxGlowStage(IDirect3DDevice9* device, DWORD stage, DWORD op, DWORD arg1, DWORD arg2, DWORD arg0 = D3DTA_CURRENT)
	{
		device->SetTextureStageState(stage, D3DTSS_COLOROP, op);
		device->SetTextureStageState(stage, D3DTSS_COLORARG1, arg1);
		device->SetTextureStageState(stage, D3DTSS_COLORARG2, arg2);
		device->SetTextureStageState(stage, D3DTSS_COLORARG0, arg0);
		device->SetTextureStageState(stage, D3DTSS_ALPHAOP, op == D3DTOP_DISABLE ? D3DTOP_DISABLE : D3DTOP_SELECTARG1);
		device->SetTextureStageState(stage, D3DTSS_ALPHAARG1, D3DTA_TFACTOR);
		device->SetTextureStageState(stage, D3DTSS_TEXCOORDINDEX, stage);
		device->SetTextureStageState(stage, D3DTSS_TEXTURETRANSFORMFLAGS, D3DTTFF_DISABLE);
		device->SetTextureStageState(stage, D3DTSS_RESULTARG, D3DTA_CURRENT);
	}

	static bool DrawXboxGlow()
	{
		IDirect3DDevice9* device = Game::D3DDevice();
		IDirect3DTexture9* reduced = *Module::exe_ptr<IDirect3DTexture9*>(LatestTex_Addr);
		if (!device || !reduced)
			return false;

		const float* param = Module::exe_ptr<float>(GlowParam0_Addr);
		const int row = XboxGlowRow();
		const int passes = *Module::exe_ptr<int>(GlowAmount_Addr);
		const float step1 = param[11], step2 = param[12];
		if (passes <= 0 || passes > 16 || !(step1 >= 0.0f && step1 < 8.0f) || !(step2 >= 0.0f && step2 < 8.0f))
			return false;

		// Threshold = 1 - strength * colour * fade. The table holds it unfaded; the
		// game fades field 6 of the live copy between stages, so the fade is read
		// back from it against the row it was copied from.
		float fade = 1.0f;
		const int sourceRow = row >= 0 ? row : XboxGlowRow(GlowParamTable_Rows);
		if (sourceRow >= 0)
		{
			const float target = *Module::exe_ptr<float>(GlowFadeTarget_Addr);
			const float rowValue = Module::exe_ptr<float>(GlowParamTable_Addr + sourceRow * GlowRowSize)[6];
			if (rowValue != target)
				fade = (param[6] - target) / (rowValue - target);
			fade = std::clamp(fade, 0.0f, 1.0f);
		}
		float threshold[3];
		for (int c = 0; c < 3; c++)
			threshold[c] = std::clamp(1.0f - (1.0f - param[7 + c]) * fade, 0.0f, 1.0f);

		// The table keeps two of the three blur steps of the Xbox; the first one
		// continues the same progression.
		const float step0 = std::max(0.0f, 2.0f * step1 - step2);

		// Logged when the source row or the fade (in tenths) changes.
		static int loggedKey = -1;
		const int logKey = (sourceRow + 1) * 100 + int(fade * 10.0f);
		if (logKey != loggedKey)
		{
			loggedKey = logKey;
			spdlog::info("RestoreSkyGlow: Xbox glow, table row {} ({}), {} passes, threshold {:.3f} {:.3f} {:.3f} (fade {:.3f}), blur {:.2f} {:.2f} {:.2f}",
				sourceRow, row >= 0 ? "OutRun 2 course" : "other stage, its own row", passes,
				threshold[0], threshold[1], threshold[2], fade, step0, step1, step2);
		}

		D3DSURFACE_DESC rd;
		if (FAILED(reduced->GetLevelDesc(0, &rd)))
			return false;
		if (XboxGlowW != rd.Width || XboxGlowH != rd.Height || !XboxGlowTex[0] || !XboxGlowTex[1])
		{
			ReleaseXboxGlow();
			for (auto*& t : XboxGlowTex)
				if (FAILED(device->CreateTexture(rd.Width, rd.Height, 1, D3DUSAGE_RENDERTARGET, D3DFMT_A8R8G8B8,
					D3DPOOL_DEFAULT, &t, nullptr)))
				{
					ReleaseXboxGlow();
					return false;
				}
			XboxGlowW = rd.Width;
			XboxGlowH = rd.Height;
			spdlog::info("RestoreSkyGlow: Xbox glow buffers {}x{}", XboxGlowW, XboxGlowH);
		}
		if (!XboxGlowState && FAILED(device->CreateStateBlock(D3DSBT_ALL, &XboxGlowState)))
			return false;

		IDirect3DSurface9* frame = nullptr;
		IDirect3DSurface9* depth = nullptr;
		IDirect3DSurface9* glow[2] = {};
		D3DVIEWPORT9 viewport;
		device->GetRenderTarget(0, &frame);
		device->GetDepthStencilSurface(&depth);
		device->GetViewport(&viewport);
		XboxGlowTex[0]->GetSurfaceLevel(0, &glow[0]);
		XboxGlowTex[1]->GetSurfaceLevel(0, &glow[1]);
		XboxGlowState->Capture();

		device->SetDepthStencilSurface(nullptr);
		device->SetVertexShader(nullptr);
		device->SetPixelShader(nullptr);
		device->SetFVF(D3DFVF_XYZRHW | D3DFVF_TEX4);
		device->SetRenderState(D3DRS_ZENABLE, FALSE);
		device->SetRenderState(D3DRS_ZWRITEENABLE, FALSE);
		device->SetRenderState(D3DRS_ALPHATESTENABLE, FALSE);
		device->SetRenderState(D3DRS_STENCILENABLE, FALSE);
		device->SetRenderState(D3DRS_CULLMODE, D3DCULL_NONE);
		device->SetRenderState(D3DRS_SCISSORTESTENABLE, FALSE);
		device->SetRenderState(D3DRS_FOGENABLE, FALSE);
		device->SetRenderState(D3DRS_SPECULARENABLE, FALSE);
		device->SetRenderState(D3DRS_SRGBWRITEENABLE, FALSE);
		device->SetRenderState(D3DRS_SEPARATEALPHABLENDENABLE, FALSE);
		device->SetRenderState(D3DRS_BLENDOP, D3DBLENDOP_ADD);
		device->SetRenderState(D3DRS_COLORWRITEENABLE, D3DCOLORWRITEENABLE_RED | D3DCOLORWRITEENABLE_GREEN | D3DCOLORWRITEENABLE_BLUE);
		for (DWORD s = 0; s < 4; s++)
		{
			device->SetSamplerState(s, D3DSAMP_MINFILTER, D3DTEXF_LINEAR);
			device->SetSamplerState(s, D3DSAMP_MAGFILTER, D3DTEXF_LINEAR);
			device->SetSamplerState(s, D3DSAMP_MIPFILTER, D3DTEXF_NONE);
			device->SetSamplerState(s, D3DSAMP_ADDRESSU, D3DTADDRESS_CLAMP);
			device->SetSamplerState(s, D3DSAMP_ADDRESSV, D3DTADDRESS_CLAMP);
			device->SetSamplerState(s, D3DSAMP_SRGBTEXTURE, FALSE);
		}
		const float zero[4] = {};
		const float w = float(XboxGlowW), h = float(XboxGlowH);

		// Threshold: reduced frame minus the threshold colour into buffer 0, which
		// buffer 1 starts as a copy of.
		device->SetRenderTarget(0, glow[0]);
		device->SetRenderState(D3DRS_ALPHABLENDENABLE, FALSE);
		device->SetRenderState(D3DRS_TEXTUREFACTOR, D3DCOLOR_COLORVALUE(threshold[0], threshold[1], threshold[2], 0.0f));
		device->SetTexture(0, reduced);
		XboxGlowStage(device, 0, D3DTOP_SUBTRACT, D3DTA_TEXTURE, D3DTA_TFACTOR);
		XboxGlowStage(device, 1, D3DTOP_DISABLE, D3DTA_TEXTURE, D3DTA_CURRENT);
		XboxGlowQuad(device, w, h, zero, zero);
		device->StretchRect(glow[0], nullptr, glow[1], nullptr, D3DTEXF_POINT);

		// Blur: four taps at (+-d, +-d), averaged (stages 1-3: current + tap * 1/4),
		// ADDED onto the other buffer. d is in units of the console's 160x120
		// buffer (its height), kept square in screen pixels at any aspect ratio.
		device->SetRenderState(D3DRS_ALPHABLENDENABLE, TRUE);
		device->SetRenderState(D3DRS_SRCBLEND, D3DBLEND_ONE);
		device->SetRenderState(D3DRS_DESTBLEND, D3DBLEND_ONE);
		device->SetRenderState(D3DRS_TEXTUREFACTOR, D3DCOLOR_COLORVALUE(0.25f, 0.25f, 0.25f, 0.0f));
		XboxGlowStage(device, 0, D3DTOP_MODULATE, D3DTA_TEXTURE, D3DTA_TFACTOR);
		for (DWORD s = 1; s < 4; s++)
			XboxGlowStage(device, s, D3DTOP_MULTIPLYADD, D3DTA_TEXTURE, D3DTA_TFACTOR, D3DTA_CURRENT); // arg1 * arg2 + arg0
		float d = step0, e = step1;
		int k = 0;
		for (int i = 0; i < passes; i++)
		{
			const float dv = d / 120.0f;
			const float du = dv * h / w;
			const float tu[4] = { -du, du, du, -du };
			const float tv[4] = { -dv, -dv, dv, dv };
			device->SetRenderTarget(0, glow[k ^ 1]);
			for (DWORD s = 0; s < 4; s++)
				device->SetTexture(s, XboxGlowTex[k]);
			XboxGlowQuad(device, w, h, tu, tv);
			d += e;
			e += step2;
			k ^= 1;
		}

		// Composite: frame += glow, stretched over the frame.
		D3DSURFACE_DESC fd = {};
		if (frame)
			frame->GetDesc(&fd);
		device->SetRenderTarget(0, frame);
		XboxGlowStage(device, 0, D3DTOP_SELECTARG1, D3DTA_TEXTURE, D3DTA_CURRENT);
		XboxGlowStage(device, 1, D3DTOP_DISABLE, D3DTA_TEXTURE, D3DTA_CURRENT);
		device->SetTexture(0, XboxGlowTex[k]);
		for (DWORD s = 1; s < 4; s++)
			device->SetTexture(s, nullptr);
		XboxGlowQuad(device, float(fd.Width), float(fd.Height), zero, zero);

		XboxGlowState->Apply();
		device->SetRenderTarget(0, frame);
		device->SetDepthStencilSurface(depth);
		device->SetViewport(&viewport);
		for (auto* s : { frame, depth, glow[0], glow[1] })
			if (s)
				s->Release();
		return true;
	}

	// The SP/C2C stages' own glow is the alpha-mask glow above: their rows raise the
	// exposure (field 0) and other alpha-path fields, which the OutRun 2 rows leave
	// neutral. Their threshold fields 7-9 are often 1.0 (no colour glow), so they
	// must keep their own glow; XboxOnAll only adds the colour glow on top where the
	// row has a threshold below 1.
	static bool XboxGlowRowHasThreshold()
	{
		const float* param = Module::exe_ptr<float>(GlowParam0_Addr);
		return param[7] < 1.0f || param[8] < 1.0f || param[9] < 1.0f;
	}

	// (6) The glow extract (ps_1_1 bytecode the game creates at InitFilter) keeps a texel
	// when dot(alpha * (2 * colour - 1) - (2 * c0 - 1), 2 * c1 - 1) >= 0, c1 being the
	// stage's colour direction. On the NV2A the dot product feeds the test. The PC
	// bytecode computes it with dp3_x2 r1.xyz and co-issues the test,
	// add r0.w, -r1.z, c7.w, in the same slot; co-issued instructions read their
	// sources before either writes, so the test reads the r1.z of the step before,
	// alpha * (2 * blue - 1) - (2 * c0.b - 1): blue alone instead of the direction.
	// Where the direction is roughly neutral (Sunny Beach) that is close enough; where
	// it is warm (National Park's (1, 1, -1): autumn leaves, clouds) it keeps the blue
	// sky and drops what should glow, and the stage loses its glow. Measured against
	// the game's own extract output: the "reads the old r1.z" model matches it.
	//
	// The fix moves the mask step, sub_x4_sat r1.xyz, t0.w, c2, from the end to just
	// after the dp3 and co-issues the test with it instead: the test then reads r1.z
	// after the dp3 (the dot) and before the mask step overwrites it. Same eight
	// arithmetic slots, the ps_1_1 limit (a ninth, as in letting the test run on its
	// own, makes CreatePixelShader fail and the extract runs with no shader: the whole
	// frame glows). Tokens 29-54 of the bytecode, before and after:
	static constexpr int GlowExtract_Bytecode_Addr = 0x222348;
	static constexpr int GlowExtract_First = 29;
	static constexpr uint32_t GlowExtract_Original[] = {
		0x00000008, 0x81070001, 0x80E40001, 0x84E40000,             // dp3_x2 r1.xyz, r1, r0_bx2
		0x40000002, 0x80080000, 0x81AA0001, 0xA0FF0007,             // + add r0.w, -r1.z, c7.w
		0x00000050, 0x80070000, 0x80FF0000, 0xA0FF0006, 0xB0E40000, // cnd r0.xyz, r0.w, c6.w, t0
		0x40000050, 0x80080000, 0x80FF0000, 0xA0E40006, 0xA0FF0007, // + cnd r0.w, r0.w, c6, c7.w
		0x00000003, 0x82170001, 0xB0FF0000, 0xA0E40002,             // sub_x4_sat r1.xyz, t0.w, c2
		0x00000003, 0x80070000, 0x80E40000, 0x86E40001,             // sub r0.xyz, r0, 1-r1
	};
	static constexpr uint32_t GlowExtract_Fixed[] = {
		0x00000008, 0x81070001, 0x80E40001, 0x84E40000,             // dp3_x2 r1.xyz, r1, r0_bx2
		0x00000003, 0x82170001, 0xB0FF0000, 0xA0E40002,             // sub_x4_sat r1.xyz, t0.w, c2
		0x40000002, 0x80080000, 0x81AA0001, 0xA0FF0007,             // + add r0.w, -r1.z, c7.w
		0x00000050, 0x80070000, 0x80FF0000, 0xA0FF0006, 0xB0E40000, // cnd r0.xyz, r0.w, c6.w, t0
		0x40000050, 0x80080000, 0x80FF0000, 0xA0E40006, 0xA0FF0007, // + cnd r0.w, r0.w, c6, c7.w
		0x00000003, 0x80070000, 0x80E40000, 0x86E40001,             // sub r0.xyz, r0, 1-r1
	};
	static_assert(sizeof(GlowExtract_Original) == sizeof(GlowExtract_Fixed));

	inline static SafetyHookInline DispGlowFilter_hook = {};

	// SkyGlowStrength: the glow pass only ever adds to the frame, so the result at
	// strength s is before + s * (after - before). The frame is copied before the
	// pass, and afterwards mixed back with alpha blending (blend factors stay within
	// 0..1): s <= 1: frame = after * s + before * (1 - s); s > 1: the glow alone,
	// after - before, is added once more scaled by (s - 1).
	inline static IDirect3DTexture9* GlowStrengthTex[2] = {};
	inline static UINT GlowStrengthW = 0, GlowStrengthH = 0;
	static void ReleaseGlowStrength()
	{
		for (auto*& t : GlowStrengthTex)
			if (t) { t->Release(); t = nullptr; }
		GlowStrengthW = GlowStrengthH = 0;
	}
	static void GlowStrengthQuad(IDirect3DDevice9* device, IDirect3DTexture9* tex, float w, float h)
	{
		struct V { float x, y, z, rhw, u, v; };
		const V q[4] = { { -0.5f, -0.5f, 0, 1, 0, 0 }, { w - 0.5f, -0.5f, 0, 1, 1, 0 },
			{ -0.5f, h - 0.5f, 0, 1, 0, 1 }, { w - 0.5f, h - 0.5f, 0, 1, 1, 1 } };
		device->SetTexture(0, tex);
		device->DrawPrimitiveUP(D3DPT_TRIANGLESTRIP, 2, q, sizeof(V));
	}
	static void __stdcall DispGlowFilter_strength()
	{
		const float s = float(Settings::SkyGlowStrength);
		IDirect3DDevice9* device = Game::D3DDevice();
		IDirect3DSurface9* frame = nullptr;
		if (s == 1.0f || !device || FAILED(device->GetRenderTarget(0, &frame)) || !frame)
		{
			if (frame) frame->Release();
			DispGlowFilter_dest();
			return;
		}
		D3DSURFACE_DESC fd = {};
		frame->GetDesc(&fd);
		if (fd.Width != GlowStrengthW || fd.Height != GlowStrengthH)
		{
			ReleaseGlowStrength();
			bool ok = true;
			for (auto*& t : GlowStrengthTex)
				ok = ok && SUCCEEDED(device->CreateTexture(fd.Width, fd.Height, 1, D3DUSAGE_RENDERTARGET, fd.Format, D3DPOOL_DEFAULT, &t, nullptr));
			if (!ok) { ReleaseGlowStrength(); frame->Release(); DispGlowFilter_dest(); return; }
			GlowStrengthW = fd.Width; GlowStrengthH = fd.Height;
		}
		IDirect3DSurface9* before = nullptr;
		GlowStrengthTex[0]->GetSurfaceLevel(0, &before);
		device->StretchRect(frame, nullptr, before, nullptr, D3DTEXF_POINT);

		DispGlowFilter_dest();

		IDirect3DStateBlock9* sb = nullptr;
		device->CreateStateBlock(D3DSBT_ALL, &sb);
		IDirect3DSurface9* rt = nullptr;
		IDirect3DSurface9* depth = nullptr;
		device->GetRenderTarget(0, &rt);
		device->GetDepthStencilSurface(&depth);
		device->SetRenderTarget(0, frame);
		device->SetDepthStencilSurface(nullptr);
		device->SetVertexShader(nullptr);
		device->SetPixelShader(nullptr);
		device->SetFVF(D3DFVF_XYZRHW | D3DFVF_TEX1);
		device->SetRenderState(D3DRS_ZENABLE, FALSE);
		device->SetRenderState(D3DRS_ALPHATESTENABLE, FALSE);
		device->SetRenderState(D3DRS_STENCILENABLE, FALSE);
		device->SetRenderState(D3DRS_CULLMODE, D3DCULL_NONE);
		device->SetRenderState(D3DRS_SCISSORTESTENABLE, FALSE);
		device->SetRenderState(D3DRS_FOGENABLE, FALSE);
		device->SetRenderState(D3DRS_SRGBWRITEENABLE, FALSE);
		device->SetRenderState(D3DRS_SEPARATEALPHABLENDENABLE, FALSE);
		device->SetRenderState(D3DRS_COLORWRITEENABLE, D3DCOLORWRITEENABLE_RED | D3DCOLORWRITEENABLE_GREEN | D3DCOLORWRITEENABLE_BLUE);
		device->SetRenderState(D3DRS_ALPHABLENDENABLE, TRUE);
		device->SetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_SELECTARG1);
		device->SetTextureStageState(0, D3DTSS_COLORARG1, D3DTA_TEXTURE);
		device->SetTextureStageState(0, D3DTSS_ALPHAOP, D3DTOP_SELECTARG1);
		device->SetTextureStageState(0, D3DTSS_ALPHAARG1, D3DTA_TEXTURE);
		device->SetTextureStageState(1, D3DTSS_COLOROP, D3DTOP_DISABLE);
		device->SetSamplerState(0, D3DSAMP_MINFILTER, D3DTEXF_POINT);
		device->SetSamplerState(0, D3DSAMP_MAGFILTER, D3DTEXF_POINT);
		device->SetSamplerState(0, D3DSAMP_MIPFILTER, D3DTEXF_NONE);
		device->SetSamplerState(0, D3DSAMP_SRGBTEXTURE, FALSE);
		const D3DVIEWPORT9 vp = { 0, 0, fd.Width, fd.Height, 0.0f, 1.0f };
		device->SetViewport(&vp);
		const float w = float(fd.Width), h = float(fd.Height);
		auto factor = [](float f) { int v = int(f * 255.0f + 0.5f); v = v < 0 ? 0 : v > 255 ? 255 : v; return D3DCOLOR_ARGB(v, v, v, v); };
		if (s < 1.0f)
		{
			// frame = before * (1 - s) + after * s
			device->SetRenderState(D3DRS_BLENDOP, D3DBLENDOP_ADD);
			device->SetRenderState(D3DRS_BLENDFACTOR, factor(1.0f - s));
			device->SetRenderState(D3DRS_SRCBLEND, D3DBLEND_BLENDFACTOR);
			device->SetRenderState(D3DRS_DESTBLEND, D3DBLEND_INVBLENDFACTOR);
			GlowStrengthQuad(device, GlowStrengthTex[0], w, h);
		}
		else
		{
			// glow = after - before, never negative, worked out on its own so the 8-bit
			// frame isn't clipped part way through; then frame = after + (s - 1) * glow
			IDirect3DSurface9* glow = nullptr;
			GlowStrengthTex[1]->GetSurfaceLevel(0, &glow);
			device->StretchRect(frame, nullptr, glow, nullptr, D3DTEXF_POINT);
			device->SetRenderTarget(0, glow);
			device->SetViewport(&vp);
			device->SetRenderState(D3DRS_BLENDOP, D3DBLENDOP_REVSUBTRACT);
			device->SetRenderState(D3DRS_SRCBLEND, D3DBLEND_ONE);
			device->SetRenderState(D3DRS_DESTBLEND, D3DBLEND_ONE);
			GlowStrengthQuad(device, GlowStrengthTex[0], w, h);

			device->SetRenderTarget(0, frame);
			device->SetViewport(&vp);
			device->SetRenderState(D3DRS_BLENDOP, D3DBLENDOP_ADD);
			device->SetRenderState(D3DRS_BLENDFACTOR, factor(s - 1.0f));
			device->SetRenderState(D3DRS_SRCBLEND, D3DBLEND_BLENDFACTOR);
			GlowStrengthQuad(device, GlowStrengthTex[1], w, h);
			glow->Release();
		}
		if (sb) { sb->Apply(); sb->Release(); }
		device->SetRenderTarget(0, rt ? rt : frame);
		device->SetDepthStencilSurface(depth);
		if (rt) rt->Release();
		if (depth) depth->Release();
		before->Release();
		frame->Release();
	}

	static void __stdcall DispGlowFilter_dest()
	{
		const GlowStyle style = GlowStyle(Settings::SkyGlowStyle.get());
		// The original's own conditions: glow switched on in the render config,
		// and a stage that has glow (pass count 0 = off, on the Xbox too).
		const bool glowOn = (style == GlowStyle::XboxOnOutRun2 || style == GlowStyle::XboxOnAll)
			&& (*Module::exe_ptr<uint8_t>(RenderCfgGlow_Addr) & 3) == 2
			&& *Module::exe_ptr<int>(GlowAmount_Addr) != 0;

		// OutRun 2 course: the Xbox glow alone (its rows give the alpha glow nothing).
		if (glowOn && XboxGlowRow() >= 0 && DrawXboxGlow())
			return;

		// Other stages, XboxOnAll: colour glow first (it only reads the reduced frame
		// and writes RGB), then the stage's own alpha-mask glow as usual.
		if (glowOn && style == GlowStyle::XboxOnAll && XboxGlowRowHasThreshold())
			DrawXboxGlow();

		DispGlowFilter_hook.stdcall();
	}

	inline static SafetyHookInline ClearBuffer_hook = {};
	static int __cdecl ClearBuffer_dest(int a1)
	{
		uint32_t* backColor = Module::exe_ptr<uint32_t>(BackColor_Addr);
		const uint32_t prevColor = *backColor;

		if (Game::is_in_game() || *Game::current_mode == GameState::STATE_GAMEOVER)
		{
			float exposure = 0.25f * *Module::exe_ptr<float>(GlowParam0_Addr);

			int alpha = int(exposure * 255.0f);
			if (alpha < 0)
				alpha = 0;
			if (alpha > 255)
				alpha = 255;

			*backColor = (prevColor & 0x00FFFFFF) | (uint32_t(alpha) << 24);
		}

		int result = ClearBuffer_hook.ccall<int>(a1);

		// Only the clear needs the exposure in there; leaving it set changes what
		// every later clear starts from, including the menus after a race.
		*backColor = prevColor;

		return result;
	}

public:
	std::string_view description() override
	{
		return "RestoreSkyGlow";
	}

	void declare_settings() override
	{
		// The buffers are sized from the factor, so a change has to resize them.
		// SkyGlowTwoStep is read inside MakeReduceBuff on every call, so nothing
		// needs declaring for it at all.
		Settings::SkyGlowFactor.watch([] { RebuildGlowBuffers(); });
		// Disabled switches the effect off, which frees or makes the buffers
		Settings::SkyGlowStyle.watch([] { RebuildGlowBuffers(); });

		Settings::SkyGlowTwoStep.hidden(true); // Hidden: declutter UI, most won't need to ever change this.
		Settings::SkyGlowFactor.hidden(true); // Hidden: ^
	}

	bool apply() override
	{
		// Note: hooks/patches are always applied regardless of INI settings, so they can be changed at runtime
		Memory::VP::Patch(Module::exe_ptr<uint8_t>(GlowEnabled_Addr), uint8_t(GlowStyle(Settings::SkyGlowStyle.get()) != GlowStyle::Disabled ? 1 : 0));

		// The alpha mask fixes (1)-(3) stay on for every style: the SP/C2C stages
		// keep their own glow in XboxOnAll too.
		{
			Memory::VP::Patch(Module::exe_ptr(AlphaOpTable_ps11_Entry0Snippet), uintptr_t(Snippet_ps11));
			Memory::VP::Patch(Module::exe_ptr(AlphaOpTable_ps14_Entry0Snippet), uintptr_t(Snippet_ps14));

			for (int addr : { AlphaRefCompare_Imm, AlphaRefReassert_Imm })
				Memory::VP::Patch(Module::exe_ptr<uint32_t>(addr), uint32_t(1));

			Memory::VP::Patch(Module::exe_ptr(MaterialKeepsAlpha_Addr), { 0x30, 0xC0 }); // and al, 1 -> xor al, al

			// (6) Extract shader co-issue: see GlowExtract_* above.
			uint32_t* code = Module::exe_ptr<uint32_t>(GlowExtract_Bytecode_Addr) + GlowExtract_First;
			if (memcmp(code, GlowExtract_Original, sizeof(GlowExtract_Original)) != 0)
				spdlog::warn("RestoreSkyGlow: glow extract shader not as expected, colour test left as is");
			else
				Memory::VP::Patch(code, std::to_array(GlowExtract_Fixed));
		}

		// jz over the one time setup, six bytes.
		Memory::VP::Nop(Module::exe_ptr(InitFilter_EnabledCheck_Addr), 6);

		GlowInit_hook = safetyhook::create_inline(Module::exe_ptr(GlowInit_Addr), GlowInit_dest);
		ClearBuffer_hook = safetyhook::create_inline(Module::exe_ptr(ClearBuffer_Addr), ClearBuffer_dest);
		MakeReduceBuff_hook = safetyhook::create_inline(Module::exe_ptr(MakeReduceBuff_Addr), MakeReduceBuff_dest);
		GlowRelease_hook = safetyhook::create_inline(Module::exe_ptr(GlowRelease_Addr), GlowRelease_dest);
		BlurGlowImage_hook = safetyhook::create_inline(Module::exe_ptr(BlurGlowImage_Addr), BlurGlowImage_dest);
		DispGlowFilter_hook = safetyhook::create_inline(Module::exe_ptr(DispGlowFilter_Addr), DispGlowFilter_strength);
		if (!DispGlowFilter_hook)
			spdlog::warn("RestoreSkyGlow: DispGlowFilter hook failed, SkyGlowStyle has no effect");
		PsSetPixelShader_hook = safetyhook::create_inline(Module::exe_ptr(PsSetPixelShader_Addr), PsSetPixelShader_dest);

		if (!GlowInit_hook || !MakeReduceBuff_hook || !GlowRelease_hook || !BlurGlowImage_hook
			|| !ClearBuffer_hook || !PsSetPixelShader_hook)
			return false;

		// Mid hook rather than inline: vsSetMaterial is __usercall, and the
		// exposure only exists in a register partway through it.
		Exposure_hook = safetyhook::create_mid(Module::exe_ptr(VsSetMaterial_Exposure_Addr), Exposure_dest);

		// Read inside MakeReduceBuff on every call, so nothing to re-do.

		// The buffers are sized from the factor, so a change has to resize them.
		return true;
	}

	// Resizing the glow buffers means tearing down what the old size allocated.
	static void RebuildGlowBuffers()
	{
		// declare_settings runs whether or not the hooks installed, so a change
		// can reach here after apply gave up. The release path calls through
		// these, which would be a jump into nothing.
		if (!GlowInit_hook || !GlowRelease_hook)
			return;

		// Release before patching the enabled byte, so it frees resources if needed
		GlowRelease_dest();
		Memory::VP::Patch(Module::exe_ptr<uint8_t>(GlowEnabled_Addr), uint8_t(GlowStyle(Settings::SkyGlowStyle.get()) != GlowStyle::Disabled ? 1 : 0));
		GlowInit_dest();
	}

	static RestoreSkyGlow instance;
};
RestoreSkyGlow RestoreSkyGlow::instance;

class ReflectionResolution : public Hook
{
	inline static std::array<int, 6> ReflectionResolution_Addrs = 
	{
		// Envmap_Init
		0x13B50 + 1,
		0x13BA1 + 1,
		0x13BA6 + 1,
		// D3D_CreateTemporaries
		0x17A69 + 1,
		0x17A88 + 1,
		0x17A8D + 1,
	};

public:
	std::string_view description() override
	{
		return "ReflectionResolution";
	}

	bool validate() override
	{
		return Settings::ReflectionResolution >= 2;
	}

	void declare_settings() override
	{
		Settings::ReflectionResolution.needs_restart();
	}

	bool apply() override
	{
		for (const int& addr : ReflectionResolution_Addrs)
		{
			Memory::VP::Patch(Module::exe_ptr<int>(addr), Settings::ReflectionResolution.get());
		}
		return true;
	}

	static ReflectionResolution instance;
};
ReflectionResolution ReflectionResolution::instance;

// Envmap_RenderToCubeMap redraws part of the car reflection cubemap each frame, picking
// up from the face the previous frame stopped on, so the count it works out is faces for
// this frame rather than an update rate. Vanilla asks for 3 of the 6 faces, completing a
// cubemap every second frame, which was 30 of them a second at the games 60FPS lock.
class ReflectionUpdateRate : public Hook
{
	const static int Envmap_FaceCount_Addr = 0x1447E;

	static constexpr int FacesPerCubemap = 6;

	inline static SafetyHookMid FaceCount_midhook = {};

	static void FaceCount_dest(SafetyHookContext& ctx)
	{
		// Carried between frames so a share that doesn't come to a whole number of
		// faces still averages out, 0.25 alternating one face and two. A cubemap
		// left part drawn continues next frame, as the game holds the face cursor.
		static float pendingFaces = 0.0f;

		pendingFaces += FacesPerCubemap * Settings::ReflectionUpdateRate.get();

		const int faces = int(pendingFaces);
		pendingFaces -= float(faces);

		ctx.eax = faces;
	}

public:
	std::string_view description() override
	{
		return "ReflectionUpdateRate";
	}

	bool apply() override
	{
		Memory::VP::Nop(Module::exe_ptr<uint8_t>(Envmap_FaceCount_Addr), 7);
		FaceCount_midhook = safetyhook::create_mid(Module::exe_ptr(Envmap_FaceCount_Addr), FaceCount_dest);

		return true;
	}

	static ReflectionUpdateRate instance;
};
ReflectionUpdateRate ReflectionUpdateRate::instance;

class DisableDPIScaling : public Hook
{
public:
	std::string_view description() override
	{
		return "DisableDPIScaling";
	}

	bool validate() override
	{
		return Settings::DisableDPIScaling;
	}

	void declare_settings() override
	{
		Settings::DisableDPIScaling.needs_restart();
	}

	bool apply() override
	{
		SetProcessDPIAware();
		return true;
	}

	static DisableDPIScaling instance;
};
DisableDPIScaling DisableDPIScaling::instance;

class ScreenEdgeCullFix : public Hook
{
	const static int CalcBall3D2D_Addr = 0x49E70;

	// Hook CalcBall3D2D to rescale screen-ratio positions back to 4:3 positions that game code expects
	// (fixes objects like cones being culled out before they reach edge of the screen)
	inline static SafetyHookInline dest_orig = {};
	static float __cdecl destination(float a1, Sphere* a2, Sphere* a3)
	{
		float ret = dest_orig.ccall<float>(a1, a2, a3);

		if (!Settings::ScreenEdgeCullFix)
			return ret;

		constexpr float ratio_4_3 = 4.f / 3.f;

		float ratio_screen = Game::screen_resolution->x / Game::screen_resolution->y;

		a3->f0 = (a3->f0 / ratio_screen) * ratio_4_3;
		a3->f1 = (a3->f1 * ratio_screen) / ratio_4_3;
		return ret;
	}

public:
	std::string_view description() override
	{
		return "ScreenEdgeCullFix";
	}

	bool apply() override
	{
		dest_orig = safetyhook::create_inline(Module::exe_ptr(CalcBall3D2D_Addr), destination);
		return !!dest_orig;
	}

	static ScreenEdgeCullFix instance;
};
ScreenEdgeCullFix ScreenEdgeCullFix::instance;

class DisableStageCulling : public Hook
{
	const static int CalcCulling_PatchAddr = 0x501F;

public:
	std::string_view description() override
	{
		return "DisableStageCulling";
	}

	void declare_settings() override
	{
		Settings::DisableStageCulling.watch([this] { apply(); });
	}

	bool apply() override
	{
		// Patch "if (CheckCulling(...))" -> no-op
		static TogglePatch patch(Module::exe_ptr(CalcCulling_PatchAddr), { 0x90, 0x90 });
		patch.set(Settings::DisableStageCulling);
		return true;
	}

	static DisableStageCulling instance;
};
DisableStageCulling DisableStageCulling::instance;

class DisableVehicleLODs : public Hook
{
	const static int DispOthcar_PatchAddr = 0xAE4E9;
public:
	std::string_view description() override
	{
		return "DisableVehicleLODs";
	}

	void declare_settings() override
	{
		Settings::DisableVehicleLODs.watch([this] { apply(); });
	}

	bool apply() override
	{
		// Patch "eax = car.LodNumber" -> "eax = 0"
		static TogglePatch patch(Module::exe_ptr(DispOthcar_PatchAddr), { 0x90, 0x31, 0xC0 });
		patch.set(Settings::DisableVehicleLODs);

		return true;
	}

	static DisableVehicleLODs instance;
};
DisableVehicleLODs DisableVehicleLODs::instance;

class FixZBufferPrecision : public Hook
{
	const static int CalcCameraMatrix_Addr = 0x84BD0;
	const static int Clr_SceneEffect_Addr = 0xBE70;

	inline static SafetyHookInline CalcCameraMatrix = {};

	static inline bool allow_znear_override = true;
	static void CalcCameraMatrix_dest(EvWorkCamera* camera)
	{
		// improve z-buffer precision by increasing znear
		// game default is 0.1 which reduces precision of far objects massively, causing z-fighting and objects not drawing properly

		if (allow_znear_override)
		{
			// only set znear to 1 if...
			if ((camera->cam_mode_34A == 2 || camera->cam_mode_34A == 0) // ... in third-person or FPV
				&& camera->cam_mode_timer_364 == 0 // ... not switching cameras
				&& (*Game::current_mode == STATE_GAME || *Game::current_mode == STATE_GOAL)) // ... we're in main game state (not in STATE_START cutscene etc)
			{
				camera->perspective_znear_BC = 1.0f;
			}
			else
			{
				if (camera->cam_mode_timer_364 != 0 || *Game::current_mode != STATE_GAME)
					camera->perspective_znear_BC = 0.1f; // set znear to 0.1 during camera switch / cutscene
				else
				{
					float in_car_view_znear = 0.25f; // 0.25 seems fine for in-car view, doesn't improve as much as 1.0f but still better than 0.1f
					auto* pl_car = Game::pl_car();
					if (pl_car)
					{
						if (pl_car->car_kind_11 == 7) // 360SP still shows gap with 0.25
							in_car_view_znear = 0.2f;
					}

					camera->perspective_znear_BC = in_car_view_znear;
				} 
			}
		}
		CalcCameraMatrix.call(camera);
	}

	// hook Clr_SceneEffect so we can reset camera z-near before screen effects are draw
	inline static SafetyHookInline Clr_SceneEffect = {};
	static void Clr_SceneEffect_dest(int a1)
	{
		FixZBufferPrecision::allow_znear_override = false;

		EvWorkCamera* camera = Module::exe_ptr<EvWorkCamera>(0x39FE10);

		float prev = camera->perspective_znear_BC;

		// apply vanilla znear
		camera->perspective_znear_BC = 0.05f; // game default = 0.1, but that causes lens flare to slightly clip, 0.05 allows it to fade properly
		CalcCameraMatrix_dest(camera);

		Clr_SceneEffect.call(a1);

		// restore orig znear
		camera->perspective_znear_BC = prev;
		CalcCameraMatrix_dest(camera);

		FixZBufferPrecision::allow_znear_override = true;
	}

public:
	std::string_view description() override
	{
		return "FixZBufferPrecision";
	}

	bool validate() override
	{
		return Settings::FixZBufferPrecision;
	}

	void declare_settings() override
	{
		Settings::FixZBufferPrecision.needs_restart();
	}

	bool apply() override
	{
		CalcCameraMatrix = safetyhook::create_inline(Module::exe_ptr(CalcCameraMatrix_Addr), CalcCameraMatrix_dest);
		if (!CalcCameraMatrix)
			return false;

		Clr_SceneEffect = safetyhook::create_inline(Module::exe_ptr(Clr_SceneEffect_Addr), Clr_SceneEffect_dest);
		return !!Clr_SceneEffect;
	}

	static FixZBufferPrecision instance;
};
FixZBufferPrecision FixZBufferPrecision::instance;

class TransparencySupersampling : public Hook
{
	const static int DeviceInitHookAddr = 0xEC2F;
	const static int DeviceResetHookAddr = 0x17A20;

	inline static SafetyHookMid dest_hook = {};
	inline static SafetyHookMid deviceReset_hook = {};
	static void destination(safetyhook::Context& ctx)
	{
		static D3DADAPTER_IDENTIFIER9 adapterId = { 0 };

		if (adapterId.VendorId == 0)
		{
			auto* d3d = Game::D3D();
			if (!d3d || !SUCCEEDED(d3d->GetAdapterIdentifier(*Game::D3DAdapterNum, 0, &adapterId)))
				adapterId.VendorId = 0xFFFF;
		}

		if (adapterId.VendorId == 0x10DE) // NVIDIA
		{
			auto* device = Game::D3DDevice();
			spdlog::debug("TransparencySupersampling: enabling NVIDIA SSAA");
			device->SetRenderState(D3DRS_MULTISAMPLEANTIALIAS, TRUE);
			device->SetRenderState(D3DRS_ANTIALIASEDLINEENABLE, TRUE);
			device->SetRenderState(D3DRS_ALPHABLENDENABLE, TRUE);
			device->SetRenderState(D3DRS_SRCBLEND, D3DBLEND_SRCALPHA);
			device->SetRenderState(D3DRS_DESTBLEND, D3DBLEND_INVSRCALPHA);
			device->SetRenderState(D3DRS_MULTISAMPLEMASK, 0xFFFFFFFF);

			// TODO: Allow switching between ATOC/SSAA modes, may give better performance for some?
			// Enabling ATOC here causes graphical issues though.
			// (Intel apparently supports the same ATOC switch, but users have reported issues before, unsure if they were on intel)
			//device->SetRenderState(D3DRS_ADAPTIVETESS_Y, D3DFORMAT(MAKEFOURCC('A', 'T', 'O', 'C')));

			// NVIDIA transparency supersampling
			device->SetRenderState(D3DRS_ADAPTIVETESS_Y, D3DFORMAT(MAKEFOURCC('S', 'S', 'A', 'A')));
		}

		// TODO: AMD ATOC mode.
		// This causes same graphical issues that the NVIDIA ATOC above gave.
		// Maybe it can be worked into the actual rendering code instead.
#if 0
		else if (adapterId.VendorId == 0x1002) // AMD
		{
			auto* device = Game::D3DDevice();
			spdlog::debug("TransparencySupersampling: enabling AMD ATOC");
			device->SetRenderState(D3DRS_MULTISAMPLEANTIALIAS, TRUE);
			device->SetRenderState(D3DRS_ANTIALIASEDLINEENABLE, TRUE);
			device->SetRenderState(D3DRS_ALPHABLENDENABLE, TRUE);
			device->SetRenderState(D3DRS_SRCBLEND, D3DBLEND_SRCALPHA);
			device->SetRenderState(D3DRS_DESTBLEND, D3DBLEND_INVSRCALPHA);
			device->SetRenderState(D3DRS_MULTISAMPLEMASK, 0xFFFFFFFF);

			// AMD ATOC
			device->SetRenderState(D3DRS_POINTSIZE, MAKEFOURCC('A', '2', 'M', '1'));
		}
#endif
	}

public:
	std::string_view description() override
	{
		return "TransparencySupersampling";
	}

	bool validate() override
	{
		return Settings::TransparencySupersampling;
	}

	void declare_settings() override
	{
		Settings::TransparencySupersampling.needs_restart();
	}

	bool apply() override
	{
		dest_hook = safetyhook::create_mid(Module::exe_ptr(DeviceInitHookAddr), destination);
		deviceReset_hook = safetyhook::create_mid(Module::exe_ptr(DeviceResetHookAddr), destination);
		return !!dest_hook;
	}

	static TransparencySupersampling instance;
};
TransparencySupersampling TransparencySupersampling::instance;

class WindowedBorderless : public Hook
{
	const static int WinMain_BorderlessWindow_WndStyleExAddr = 0x18175;
	const static int WinMain_BorderlessWindow_WndStyleAddr = 0x1817A;
	const static int Win32_Init_DisableWindowResize_Addr1 = 0xE9E3;
	const static int Win32_Init_DisableWindowResize_Addr2 = 0xEA30;
	const static int Win32_Init_SetWindowPos_Addr = 0xEAA7;

	inline static SafetyHookMid dest_hook = {};
	static void destination(safetyhook::Context& ctx)
	{
		HWND window = HWND(ctx.ebp);
		SetWindowPos(window, 0,
			Settings::WindowPositionX, Settings::WindowPositionY, 
			Game::screen_resolution->x, Game::screen_resolution->y,
			0x40);
	}

public:
	std::string_view description() override
	{
		return "WindowedBorderless";
	}

	bool validate() override
	{
		return Settings::WindowedBorderless;
	}

	void declare_settings() override
	{
		Settings::WindowedBorderless.needs_restart();
		Settings::WindowPositionX.needs_restart();
		Settings::WindowPositionY.needs_restart();
	}

	bool apply() override
	{
		auto* patch_addr = Module::exe_ptr(WinMain_BorderlessWindow_WndStyleExAddr);
		Memory::VP::Patch(patch_addr, uint32_t(0));

		patch_addr = Module::exe_ptr(WinMain_BorderlessWindow_WndStyleAddr);
		Memory::VP::Patch(patch_addr, uint32_t(WS_POPUP));

		patch_addr = Module::exe_ptr(Win32_Init_DisableWindowResize_Addr1);
		Memory::VP::Nop(patch_addr, 6);

		patch_addr = Module::exe_ptr(Win32_Init_DisableWindowResize_Addr2);
		Memory::VP::Nop(patch_addr, 6);

		// replace original SetWindowPos call
		Memory::VP::Nop(Module::exe_ptr(Win32_Init_SetWindowPos_Addr), 0x23);
		dest_hook = safetyhook::create_mid(Module::exe_ptr(Win32_Init_SetWindowPos_Addr), destination);

		return true;
	}

	static WindowedBorderless instance;
};
WindowedBorderless WindowedBorderless::instance;

class AnisotropicFiltering : public Hook
{
	const static int ChangeTexAttribute_HookAddr1 = 0x9AD8;
	const static int ChangeTexAttribute_HookAddr2 = 0x8960;

	inline static SafetyHookMid dest_hook = {};
	static void destination(safetyhook::Context& ctx)
	{
		if (Settings::AnisotropicFiltering <= 0)
			return; // leave the games own filtering alone

		int Sampler = ctx.ebp;

		Game::D3DDevice()->SetSamplerState(Sampler, D3DSAMP_MAXANISOTROPY, Settings::AnisotropicFiltering);
	}

	// ChangeTexAttribute reads the mip filter from bits 19-20 of the material and
	// passes it straight to D3DSAMP_MIPFILTER, but first rewrites a 3 into a 1:
	// D3DTEXF_ANISOTROPIC is not a legal D3D9 mip filter, and it picks POINT rather
	// than LINEAR to replace it.
	// A material asking for the best filtering therefore gets hard mip transitions, 
	// which shimmer wherever the mip level changes quickly across a surface, thin 
	// geometry seen at an angle most of all.
	const static int MipFilter_HookAddr = 0x9B73;

	inline static SafetyHookMid mip_hook = {};
	static void mip_destination(safetyhook::Context& ctx)
	{
		if (Settings::AnisotropicFiltering <= 0)
			return;

		// Only upgrade POINT. A material that asked for no mipmapping at all is
		// left alone, since that is a deliberate choice for 2D and UI textures.
		if (ctx.esi == D3DTEXF_POINT)
			ctx.esi = D3DTEXF_LINEAR;
	}

	inline static SafetyHookMid dest_hook2 = {};
	static void destination2(safetyhook::Context& ctx)
	{
		// Checked before the filter is forced below, so 0 really does leave the
		// games filtering untouched rather than only skipping the level.
		if (Settings::AnisotropicFiltering <= 0)
			return;

		int Sampler = *(int*)(ctx.esp + 0xC);

		if (ctx.edi == D3DSAMP_MINFILTER || ctx.edi == D3DSAMP_MAGFILTER)
		{
			ctx.esi = D3DTEXF_ANISOTROPIC;

			Game::D3DDevice()->SetSamplerState(Sampler, D3DSAMP_MAXANISOTROPY, Settings::AnisotropicFiltering);
		}
	}

public:
	std::string_view description() override
	{
		return "AnisotropicFiltering";
	}

	bool apply() override
	{
		dest_hook = safetyhook::create_mid(Module::exe_ptr(ChangeTexAttribute_HookAddr1), destination);
		dest_hook2 = safetyhook::create_mid(Module::exe_ptr(ChangeTexAttribute_HookAddr2), destination2);
		mip_hook = safetyhook::create_mid(Module::exe_ptr(MipFilter_HookAddr), mip_destination);

		return true;
	}

	static AnisotropicFiltering instance;
};
AnisotropicFiltering AnisotropicFiltering::instance;

class VSyncOverride : public Hook
{
	const static int D3DInit_HookAddr = 0xEB66;

	inline static SafetyHookMid dest_hook = {};
	static void destination(safetyhook::Context& ctx)
	{
		Game::D3DPresentParams->PresentationInterval = Settings::VSync;
		if (!Settings::VSync)
			Game::D3DPresentParams->PresentationInterval = D3DPRESENT_INTERVAL_IMMEDIATE;

		// TODO: add MultiSampleType / MultiSampleQuality overrides here?
		//  (doesn't seem any of them are improvement over vanilla "DX/ANTIALIASING = 2" though...)
	}

public:
	std::string_view description() override
	{
		return "VSync";
	}

	bool validate() override
	{
		return Settings::VSync != 1;
	}

	void declare_settings() override
	{
		Settings::VSync.needs_restart();
	}

	bool apply() override
	{
		dest_hook = safetyhook::create_mid(Module::exe_ptr(D3DInit_HookAddr), destination);

		return true;
	}

	static VSyncOverride instance;
};
VSyncOverride VSyncOverride::instance;

// Brightness option from the Xbox versions.
//
// Xbox applies brightness with the hardware gamma ramp, a 256 entry lookup table per
// colour channel. PC has no ramp (D3D9 only supports one in exclusive fullscreen), so
// devs seemed to have removed the option entirely.
// 
// We restore it by copying the finished frame and drawing it back through the same table in a pixel
// shader. Point sampling makes every pixel land on exactly one table entry, so the
// output matches the Xbox ramp.
//
// Runs from the overlay's EndScene hook: after the game's UI, before the overlay.
// 
// Brightness is stored in the license at offset 0xC0, same as Xbox. PC never reads
// this field, but the license init (sub_4471A0) still sets it to the Xbox default of
// 0.5, so every license already has a valid value.
//
// The stored value is master - 0.5: 0.5 is neutral (1.0), and the 11 slider steps
// cover 0 to 10/9. Anything outside that range is treated as neutral.
namespace LicenseBrightness
{
	constexpr int Value_Addr = 0x3C24A0;     // g_Sumo_PlayerName + 0xC0, the loaded license
	constexpr int DirtyFlags_Addr = 0x3C27D4; // bit 1 has the front end save the license
	constexpr float Offset = 0.5f;
	constexpr float StoredMax = 10.0f / 9.0f;
	constexpr float Neutral = 1.0f;

	// The gamma ramp master, 0.5 to 1.611.
	float Get()
	{
		const float stored = *Module::exe_ptr<float>(Value_Addr);
		return (stored >= 0.0f && stored <= StoredMax) ? stored + Offset : Neutral;
	}

	void Set(float master)
	{
		*Module::exe_ptr<float>(Value_Addr) = std::clamp(master - Offset, 0.0f, StoredMax);
	}

	void MarkForSave()
	{
		*Module::exe_ptr<uint32_t>(DirtyFlags_Addr) |= 2;
	}
}

namespace BrightnessRamp
{
	IDirect3DPixelShader9* Shader = nullptr;
	IDirect3DTexture9* Ramp = nullptr;      // 256x1, managed, so it survives a device reset
	IDirect3DTexture9* FrameCopy = nullptr; // back buffer sized render target, default pool
	IDirect3DStateBlock9* State = nullptr;
	float RampMaster = 0.0f;

	// Only log each failure once into log file.
	void LogFailure(const char* step, HRESULT hr)
	{
		static std::set<std::string> logged;
		if (logged.insert(step).second)
			spdlog::error("BrightnessRamp: {} failed ({:08x}), brightness left unchanged", step, uint32_t(hr));
	}

	// Xbox C2C builds the ramp (sub_1A990) from { master, red, green, blue } as
	// pow(i / 255, 1 / (master * channel)), clamped and rounded to 8 bits. The
	// channel factors are always 1 there, so one curve serves all three.
	bool BuildRamp(IDirect3DDevice9* device, float master)
	{
		HRESULT hr;
		if (!Ramp && FAILED(hr = device->CreateTexture(256, 1, 1, 0, D3DFMT_A8R8G8B8, D3DPOOL_MANAGED, &Ramp, nullptr)))
		{
			LogFailure("creating the ramp texture", hr);
			return false;
		}

		D3DLOCKED_RECT locked;
		if (FAILED(hr = Ramp->LockRect(0, &locked, nullptr, 0)))
		{
			LogFailure("locking the ramp texture", hr);
			return false;
		}

		// Kept in the same float/double mix as the console code, so values that land
		// near a rounding boundary round the same way.
		const float exponent = 1.0f / master;
		uint32_t* texels = static_cast<uint32_t*>(locked.pBits);
		for (int i = 0; i < 256; i++)
		{
			const float input = float(i) * 0.003921569f;
			float value = float(std::pow(double(input), double(exponent)));
			value = std::clamp(value, 0.0f, 1.0f);
			const uint32_t entry = uint32_t(double(value) * 255.0 + 0.5);
			texels[i] = D3DCOLOR_ARGB(255, entry, entry, entry);
		}

		Ramp->UnlockRect(0);
		RampMaster = master;
		return true;
	}

	void Apply()
	{
		const float master = LicenseBrightness::Get();
		if (master == 1.0f)
			return;

		IDirect3DDevice9* device = Game::D3DDevice();
		if (!device)
			return;

		HRESULT hr;
		if (!Shader && FAILED(hr = device->CreatePixelShader(reinterpret_cast<const DWORD*>(BrightnessRampPS), &Shader)))
		{
			LogFailure("creating the pixel shader", hr);
			return;
		}
		if (RampMaster != master && !BuildRamp(device, master))
			return;

		IDirect3DSurface9* back = nullptr;
		if (FAILED(hr = device->GetBackBuffer(0, 0, D3DBACKBUFFER_TYPE_MONO, &back)))
		{
			LogFailure("getting the back buffer", hr);
			return;
		}

		D3DSURFACE_DESC desc;
		back->GetDesc(&desc);
		if (FrameCopy)
		{
			D3DSURFACE_DESC copyDesc;
			FrameCopy->GetLevelDesc(0, &copyDesc);
			if (copyDesc.Width != desc.Width || copyDesc.Height != desc.Height || copyDesc.Format != desc.Format)
			{
				FrameCopy->Release();
				FrameCopy = nullptr;
			}
		}
		if (!FrameCopy && FAILED(hr = device->CreateTexture(desc.Width, desc.Height, 1, D3DUSAGE_RENDERTARGET,
			desc.Format, D3DPOOL_DEFAULT, &FrameCopy, nullptr)))
		{
			LogFailure("creating the frame copy", hr);
			back->Release();
			return;
		}
		if (!State && FAILED(hr = device->CreateStateBlock(D3DSBT_ALL, &State)))
		{
			LogFailure("creating the state block", hr);
			back->Release();
			return;
		}

		IDirect3DSurface9* copy = nullptr;
		FrameCopy->GetSurfaceLevel(0, &copy);
		hr = device->StretchRect(back, nullptr, copy, nullptr, D3DTEXF_POINT);
		copy->Release();
		if (FAILED(hr))
		{
			LogFailure("copying the back buffer", hr);
			back->Release();
			return;
		}

		// The game keeps its own copies of device state and skips setting anything it
		// believes is already set, so everything changed here has to go back exactly.
		// A state block covers all of it but the render target and depth surface.
		State->Capture();
		IDirect3DSurface9* prevTarget = nullptr;
		IDirect3DSurface9* prevDepth = nullptr;
		device->GetRenderTarget(0, &prevTarget);
		device->GetDepthStencilSurface(&prevDepth);

		device->SetRenderTarget(0, back);
		device->SetDepthStencilSurface(nullptr);

		device->SetVertexShader(nullptr);
		device->SetPixelShader(Shader);
		device->SetFVF(D3DFVF_XYZRHW | D3DFVF_TEX1);
		device->SetRenderState(D3DRS_ZENABLE, D3DZB_FALSE);
		device->SetRenderState(D3DRS_ZWRITEENABLE, FALSE);
		device->SetRenderState(D3DRS_ALPHABLENDENABLE, FALSE);
		device->SetRenderState(D3DRS_ALPHATESTENABLE, FALSE);
		device->SetRenderState(D3DRS_STENCILENABLE, FALSE);
		device->SetRenderState(D3DRS_CULLMODE, D3DCULL_NONE);
		device->SetRenderState(D3DRS_SCISSORTESTENABLE, FALSE);
		device->SetRenderState(D3DRS_FOGENABLE, FALSE);
		device->SetRenderState(D3DRS_CLIPPLANEENABLE, 0);
		device->SetRenderState(D3DRS_SRGBWRITEENABLE, FALSE);
		device->SetRenderState(D3DRS_COLORWRITEENABLE, 0xF);

		// The game routes stage 0 texture coordinates through texgen and transforms for
		// some materials; the quad's own coordinates have to reach the shader as is.
		device->SetTextureStageState(0, D3DTSS_TEXCOORDINDEX, 0);
		device->SetTextureStageState(0, D3DTSS_TEXTURETRANSFORMFLAGS, D3DTTFF_DISABLE);

		device->SetTexture(0, FrameCopy);
		device->SetTexture(1, Ramp);
		for (DWORD s = 0; s < 2; s++)
		{
			device->SetSamplerState(s, D3DSAMP_MINFILTER, D3DTEXF_POINT);
			device->SetSamplerState(s, D3DSAMP_MAGFILTER, D3DTEXF_POINT);
			device->SetSamplerState(s, D3DSAMP_MIPFILTER, D3DTEXF_NONE);
			device->SetSamplerState(s, D3DSAMP_ADDRESSU, D3DTADDRESS_CLAMP);
			device->SetSamplerState(s, D3DSAMP_ADDRESSV, D3DTADDRESS_CLAMP);
			device->SetSamplerState(s, D3DSAMP_SRGBTEXTURE, FALSE);
		}

		// Pre-transformed quad with the half pixel offset, so each pixel samples the
		// centre of its own texel in the copy.
		struct Vertex { float x, y, z, rhw, u, v; };
		const float w = float(desc.Width) - 0.5f;
		const float h = float(desc.Height) - 0.5f;
		const Vertex quad[4] =
		{
			{ -0.5f, -0.5f, 0.0f, 1.0f, 0.0f, 0.0f },
			{ w,     -0.5f, 0.0f, 1.0f, 1.0f, 0.0f },
			{ -0.5f, h,     0.0f, 1.0f, 0.0f, 1.0f },
			{ w,     h,     0.0f, 1.0f, 1.0f, 1.0f },
		};
		hr = device->DrawPrimitiveUP(D3DPT_TRIANGLESTRIP, 2, quad, sizeof(Vertex));
		if (FAILED(hr))
			LogFailure("drawing the quad", hr);
		else
		{
			static float loggedMaster = 0.0f;
			if (loggedMaster != master)
			{
				loggedMaster = master;
				spdlog::info("BrightnessRamp: applying brightness {:.3f} to {}x{} back buffer (format {})",
					master, desc.Width, desc.Height, int(desc.Format));
			}
		}

		// Render target first: setting it resets the viewport, which the state block
		// then puts back.
		device->SetRenderTarget(0, prevTarget);
		device->SetDepthStencilSurface(prevDepth);
		State->Apply();

		for (IDirect3DSurface9* s : { prevTarget, prevDepth, back })
			if (s)
				s->Release();
	}

	// Default pool resources and state blocks have to go before a device reset.
	void Release()
	{
		if (FrameCopy)
		{
			FrameCopy->Release();
			FrameCopy = nullptr;
		}
		if (State)
		{
			State->Release();
			State = nullptr;
		}
	}
}

void BrightnessRamp_Apply()
{
	BrightnessRamp::Apply();
}

void BrightnessRamp_Release()
{
	BrightnessRamp::Release();
}

// Parts of the pause / options menu (SumoPauseMenu) the brightness row uses. The
// member functions call the game's own methods, all __thiscall.

// The menu's list of item labels; the selected row is what the input handlers read.
struct SumoMenuList
{
	int selectedRow_0;
	int itemCount_4;

	int AddItem(int item) { return Module::fn_ptr<int(__thiscall*)(SumoMenuList*, int)>(0x8E390)(this, item); }
	void Update() { Module::fn_ptr<char(__thiscall*)(SumoMenuList*)>(0x8DDA0)(this); }
	void SelectPrev() { Module::fn_ptr<int(__thiscall*)(SumoMenuList*, int)>(0x8DC10)(this, 1); }
	void SelectNext() { Module::fn_ptr<int(__thiscall*)(SumoMenuList*, int)>(0x8DC60)(this, 1); }
};

// An on / off option and the sprites showing its value.
struct SumoOptionToggle
{
	uint8_t unk_0[0x18];

	void Left() { Module::fn_ptr<char(__thiscall*)(SumoOptionToggle*)>(0x46050)(this); }
	void Right() { Module::fn_ptr<char(__thiscall*)(SumoOptionToggle*)>(0x46010)(this); }
};
static_assert(sizeof(SumoOptionToggle) == 0x18);

// A stepped slider. Its sprite is entry min + value of spriteTable, re-added each
// animation cycle by UpdateSprite, so it stops drawing once that stops being called.
struct SumoOptionSlider
{
	const void* spriteTable_0;
	uint8_t sprite_4[0xA0]; // SumoSprite
	int min_A4;
	int max_A8;
	int value_AC;
	int range_B0;
	float x_B4;
	float y_B8;
	int priority_BC;

	// The game passes the position as the raw bits of the floats.
	void Init(const void* table, int min, int max, float x, float y, int priority)
	{
		Module::fn_ptr<int(__thiscall*)(SumoOptionSlider*, const void*, int, int, int, int, int)>(0x46340)(
			this, table, min, max, std::bit_cast<int>(x), std::bit_cast<int>(y), priority);
	}
	void SetValue(int value) { Module::fn_ptr<int(__thiscall*)(SumoOptionSlider*, int)>(0x46430)(this, value); }
	int Value() { return Module::fn_ptr<int(__thiscall*)(SumoOptionSlider*)>(0x46420)(this); }
	void Left() { Module::fn_ptr<int(__thiscall*)(SumoOptionSlider*)>(0x46A20)(this); }
	void Right() { Module::fn_ptr<int(__thiscall*)(SumoOptionSlider*)>(0x469F0)(this); }
	void UpdateSprite() { Module::fn_ptr<int(__thiscall*)(SumoOptionSlider*)>(0x469C0)(this); }
	void ClearSprite() { Module::fn_ptr<void(__thiscall*)(SumoOptionSlider*)>(0xC5440)(this); }

	// The left / right arrows, shown while the value can still move that way.
	void DrawArrows(int x, int y, int width)
	{
		Module::fn_ptr<int(__thiscall*)(SumoOptionSlider*, int, int, int)>(0x463A0)(this, x, y, width);
	}
};
static_assert(sizeof(SumoOptionSlider) == 0xC0);
static_assert(offsetof(SumoOptionSlider, min_A4) == 0xA4);
static_assert(offsetof(SumoOptionSlider, priority_BC) == 0xBC);

// What a page's input handler gets back from ReadAction.
enum class SumoMenuAction
{
	Back,
	Accept,
	Up,
	Left,
	Down,
	Right,
};

struct SumoPauseMenu
{
	void** vftable_0;
	uint8_t unk_4[0x30];
	SumoMenuList menu_34;
	uint8_t unk_3C[0x6DC - 0x3C];
	SumoOptionToggle optionToggles_6DC[4]; // the options page's four toggles
	uint8_t unk_73C[0x7FC - 0x73C];
	SumoOptionSlider volumeSliders_7FC[2]; // only in use while the volume page is open
	uint8_t unk_97C[0x9AC - 0x97C];
	int state_9AC;
	int transition_9B0;
	int subState_9B4;

	SumoMenuAction ReadAction()
	{
		using ReadActionFn = int(__thiscall*)(SumoPauseMenu*, int);
		return SumoMenuAction(reinterpret_cast<ReadActionFn>(vftable_0[5])(this, 1));
	}

	// Writes the options page's toggles to the license.
	void SaveOptionToggles() { Module::fn_ptr<int(__thiscall*)(SumoPauseMenu*)>(0xD76F0)(this); }
};
static_assert(offsetof(SumoPauseMenu, menu_34) == 0x34);
static_assert(offsetof(SumoPauseMenu, optionToggles_6DC) == 0x6DC);
static_assert(offsetof(SumoPauseMenu, volumeSliders_7FC) == 0x7FC);
static_assert(offsetof(SumoPauseMenu, state_9AC) == 0x9AC);
static_assert(offsetof(SumoPauseMenu, subState_9B4) == 0x9B4);

// Restores the brightness row the PC port removed from the options page of the
// pause / options menu (SumoPauseMenu state 4). The Xbox C2C page has it as the
// first row: a slider of eleven steps above the four toggles, setting the gamma
// ramp master to step / 9 + 0.5. The PC page is the same page with that row taken
// out, and everything it used is still in the PC build: the slider widget and its
// sprites drive the volume page, and the row's label is frame 0 of the same
// sprite bank the other option labels come from.
//
// The row is put back the way the Xbox has it: its label is added as the first
// menu item, the slider is drawn on the first value row with the toggles moved
// one row down, and the page's input handler is replaced with the Xbox logic for
// five rows. The value is kept in the license, as on the Xbox.
class RestoreBrightnessOption : public Hook
{
	// The options page builds its menu from the shared option item table. That
	// table has 43 entries on PC (Xbox items 15 to 17 removed), so a copy with the
	// brightness label appended is handed to the options page only.
	static constexpr int OptionItemTable_Addr = 0x1CBF10;
	static constexpr int OptionItemTable_Count = 43;
	static constexpr int SliderSpriteTable_Addr = 0x1CC048; // bank 0x2C00F8 frames 0 - 10
	static constexpr int OptionsSetup_TablePush_Addr = 0xD74B5;
	static constexpr int OptionsSetup_ItemLoop_Addr = 0xD751B;
	static constexpr int OptionsDraw_Addr = 0xD60C0;
	static constexpr int OptionsInput_Addr = 0xD86F0;
	static constexpr int PageClose_Addr = 0xD6090;

	struct OptionItem { uint32_t spriteId, frameFirst, frameLast; };
	inline static OptionItem ItemTable[OptionItemTable_Count + 1];
	static constexpr int BrightnessItem = OptionItemTable_Count;
	static constexpr OptionItem BrightnessLabel = { 0x2C00F4, 0, 0 };

	// Layout values the menu code reads from globals: the menu origin, where the
	// Xbox places its slider, and the value column the toggles are drawn in.
	static constexpr int MenuOriginX_Addr = 0x292BBC;
	static constexpr int MenuOriginY_Addr = 0x292BC0;
	static constexpr int MenuPriority_Addr = 0x292B30;
	static constexpr int ValueColumnX_Addr = 0x292BE4;
	static constexpr int ValueColumnY_Addr = 0x292BE8;
	static constexpr int RowHeight = 16;
	static constexpr int ValueColumnWidth = 151;

	static constexpr int StateOptionsClosing = 5;
	static constexpr int EventStepInRace = 3;  // SumoFrontEnd::event_step_218 while paused in a race
	static constexpr int FrontEnd_EventStep_Offset = 0x218;
	static constexpr int SliderSteps = 10;

	inline static float ValueOnOpen = 1.0f;

	// The volume page's first slider is only used while that page is open, so the
	// options page borrows it.
	static SumoOptionSlider& BrightnessSlider(SumoPauseMenu* page) { return page->volumeSliders_7FC[0]; }

	static int StepFromValue(float master)
	{
		// The Xbox truncates, so the neutral 1.0 shows as step 4 until it is moved.
		return std::clamp(int((master - 0.5f) * 9.0f + 0.001f), 0, SliderSteps);
	}

	static float ValueFromStep(int step)
	{
		return float(step) * 0.11111111f + 0.5f;
	}

	static int EventStep()
	{
		uint8_t* frontEnd = static_cast<uint8_t*>(Game::SumoFrontEnd_singleton());
		return *reinterpret_cast<int*>(frontEnd + FrontEnd_EventStep_Offset);
	}

	// Options page setup, at the start of its item loop: the brightness label goes
	// in before the toggles' labels, and the slider is set up as the Xbox does it.
	inline static SafetyHookMid SetupHook{};
	static void Setup_dest(SafetyHookContext& ctx)
	{
		auto* page = reinterpret_cast<SumoPauseMenu*>(ctx.esi);
		page->menu_34.AddItem(BrightnessItem);

		SumoOptionSlider& slider = BrightnessSlider(page);
		slider.Init(Module::exe_ptr(SliderSpriteTable_Addr), 0, SliderSteps,
			*Module::exe_ptr<float>(MenuOriginX_Addr), *Module::exe_ptr<float>(MenuOriginY_Addr),
			*Module::exe_ptr<int>(MenuPriority_Addr));

		ValueOnOpen = LicenseBrightness::Get();
		slider.SetValue(StepFromValue(ValueOnOpen));
	}

	// The page close function the options page shares with the top level pages
	// only closes the menu. The volume page clears its slider sprites when it
	// closes, so the borrowed slider is cleared here the same way once the options
	// page is the one closing; otherwise it stays on screen on the page after.
	inline static SafetyHookMid PageCloseHook{};
	static void PageClose_dest(SafetyHookContext& ctx)
	{
		auto* page = reinterpret_cast<SumoPauseMenu*>(ctx.ecx);
		if (page->state_9AC == StateOptionsClosing)
			BrightnessSlider(page).ClearSprite();
	}

	// Draws the brightness row on the first value row, then the original rows with
	// the value column one row lower. Every row the original draws is placed from
	// that one global, and it only matters for the duration of this call.
	inline static SafetyHookInline DrawHook{};
	static void __fastcall Draw_dest(SumoPauseMenu* page, void*)
	{
		float* valueY = Module::exe_ptr<float>(ValueColumnY_Addr);
		const float valueX = *Module::exe_ptr<float>(ValueColumnX_Addr);

		SumoOptionSlider& slider = BrightnessSlider(page);
		slider.UpdateSprite();
		slider.DrawArrows(int(valueX), int(*valueY), ValueColumnWidth);

		const float originalY = *valueY;
		*valueY = float(int(originalY) + RowHeight);
		DrawHook.thiscall<void>(page);
		*valueY = originalY;
	}

	// The options page input handler, with the Xbox row layout: row 0 is the
	// brightness slider, rows 1 - 4 are the PC page's four toggles. In a race the
	// Xbox and PC both hide the first and third toggles, rows 1 and 3 here.
	inline static SafetyHookInline InputHook{};
	static int __fastcall Input_dest(SumoPauseMenu* page, void*)
	{
		int row = page->menu_34.selectedRow_0;
		page->menu_34.Update();

		if (EventStep() == EventStepInRace)
		{
			if (row >= 1)
				row++;
			if (row >= 3)
				row++;
		}

		SumoOptionSlider& slider = BrightnessSlider(page);
		SumoOptionToggle* toggle = (row >= 1 && row <= 4) ? &page->optionToggles_6DC[row - 1] : nullptr;

		switch (page->ReadAction())
		{
			case SumoMenuAction::Back: // leaves the page, brightness goes back to what it was on opening
				if (Game::SwitchOn(1 << int(SwitchId::Start)))
				{
					LicenseBrightness::Set(ValueOnOpen);
					page->state_9AC++;
					page->transition_9B0 = 2;
				}
				break;
			case SumoMenuAction::Accept: // the toggles and brightness are kept in the license and saved with it
				page->SaveOptionToggles();
				LicenseBrightness::MarkForSave();
				page->state_9AC++;
				page->subState_9B4 = 0;
				page->transition_9B0 = 1;
				break;
			case SumoMenuAction::Up:
				page->menu_34.SelectPrev();
				break;
			case SumoMenuAction::Down:
				page->menu_34.SelectNext();
				break;
			case SumoMenuAction::Left:
				if (row == 0)
				{
					slider.Left();
					LicenseBrightness::Set(ValueFromStep(slider.Value()));
				}
				else if (toggle)
					toggle->Left();
				break;
			case SumoMenuAction::Right:
				if (row == 0)
				{
					slider.Right();
					LicenseBrightness::Set(ValueFromStep(slider.Value()));
				}
				else if (toggle)
					toggle->Right();
				break;
		}
		return 0;
	}

public:
	std::string_view description() override
	{
		return "RestoreBrightnessOption";
	}

	bool validate() override
	{
		return true;
	}

	bool apply() override
	{
		uint32_t* tablePush = Module::exe_ptr<uint32_t>(OptionsSetup_TablePush_Addr);
		const OptionItem* original = Module::exe_ptr<OptionItem>(OptionItemTable_Addr);
		if (*tablePush != uint32_t(uintptr_t(original)))
		{
			spdlog::error("RestoreBrightnessOption: options page setup not as expected, brightness row left out");
			return false;
		}

		std::copy_n(original, OptionItemTable_Count, ItemTable);
		ItemTable[BrightnessItem] = BrightnessLabel;
		Memory::VP::Patch(tablePush, uint32_t(uintptr_t(ItemTable)));

		SetupHook = safetyhook::create_mid(Module::exe_ptr(OptionsSetup_ItemLoop_Addr), Setup_dest);
		DrawHook = safetyhook::create_inline(Module::exe_ptr(OptionsDraw_Addr), Draw_dest);
		InputHook = safetyhook::create_inline(Module::exe_ptr(OptionsInput_Addr), Input_dest);
		PageCloseHook = safetyhook::create_mid(Module::exe_ptr(PageClose_Addr), PageClose_dest);

		return SetupHook && DrawHook && InputHook && PageCloseHook;
	}

	static RestoreBrightnessOption instance;
};
RestoreBrightnessOption RestoreBrightnessOption::instance;

// Characters are skinned on the GPU by blending each vertex's bone matrices linearly
// (disp_body hands DrawObjectVertexBlend_Internal one inverse bind * bone matrix per
// bone of a blend part). Linear blending collapses a joint that bends far, so a raised
// arm caves the shoulder in. Dual quaternion blending keeps the volume, and since the
// game's blend is an affine function of each vertex's bind position, a bind position
// can be chosen per vertex that the game's own blend carries exactly onto the dual
// quaternion result: v' = (dqs(v) - b) * inverse(A), with A and b the weighted sums of
// the bone rotations and translations. Each blend part's vertex buffer is rewritten
// that way whenever its pose changes. Vertices on a single bone come out unchanged,
// so the seams with rigid parts stay closed.
class DualQuaternionSkinning : public Hook
{
	// ST_Rd_chara_tbl after add_offset_chara_tbl: +0x4 int16 blend part count, +0x6
	// int16 skinned bone count, +0xC blend parts, +0x10 int16 bone of each skinned slot,
	// +0x18 inverse bind matrix of each slot. A blend part is 20 bytes: +0x2 int16 bone
	// count, +0x4 int16 bones (0x8000 set: matrix comes from disp_body's override array),
	// +0x10 object id.
	struct BlendPart
	{
		uint16_t unk_0;
		int16_t bone_count;
		int16_t bones[6];
		uint32_t object_id;
	};
	static_assert(sizeof(BlendPart) == 20);

	// XMTSET +0x20 OBJECT table; OBJECT (0x3C bytes) +0x8 vertex buffers, one per stream
	// of each vertex format, +0x18 ObjectHeader (+0x24 vertex format count), +0x30
	// VtxFormatList (0x2C bytes: +0x0 stream count, +0x1C buffer size, +0x20 FVF,
	// +0x24 stride, +0x28 shader type)
	static constexpr int Object_Size = 0x3C;
	static constexpr int VtxFormat_Size = 0x2C;

	struct Quat { float w, x, y, z; };

	static Quat mul(const Quat& a, const Quat& b)
	{
		return { a.w * b.w - a.x * b.x - a.y * b.y - a.z * b.z,
			a.w * b.x + a.x * b.w + a.y * b.z - a.z * b.y,
			a.w * b.y - a.x * b.z + a.y * b.w + a.z * b.x,
			a.w * b.z + a.x * b.y - a.y * b.x + a.z * b.w };
	}

	// Rotation of a row-vector matrix (p' = p * M) as a quaternion acting on column vectors
	static Quat to_quat(const D3DMATRIX& m)
	{
		// column-form rotation is the transpose: r[i][j] = m.m[j][i]
		float r00 = m._11, r01 = m._21, r02 = m._31;
		float r10 = m._12, r11 = m._22, r12 = m._32;
		float r20 = m._13, r21 = m._23, r22 = m._33;
		float t = r00 + r11 + r22;
		Quat q;
		if (t > 0)
		{
			float s = sqrtf(t + 1.0f) * 2;
			q = { 0.25f * s, (r21 - r12) / s, (r02 - r20) / s, (r10 - r01) / s };
		}
		else if (r00 > r11 && r00 > r22)
		{
			float s = sqrtf(1.0f + r00 - r11 - r22) * 2;
			q = { (r21 - r12) / s, 0.25f * s, (r01 + r10) / s, (r02 + r20) / s };
		}
		else if (r11 > r22)
		{
			float s = sqrtf(1.0f + r11 - r00 - r22) * 2;
			q = { (r02 - r20) / s, (r01 + r10) / s, 0.25f * s, (r12 + r21) / s };
		}
		else
		{
			float s = sqrtf(1.0f + r22 - r00 - r11) * 2;
			q = { (r10 - r01) / s, (r02 + r20) / s, (r12 + r21) / s, 0.25f * s };
		}
		float n = sqrtf(q.w * q.w + q.x * q.x + q.y * q.y + q.z * q.z);
		return { q.w / n, q.x / n, q.y / n, q.z / n };
	}

	static void rotate(const Quat& q, const float v[3], float out[3])
	{
		float w = q.w, x = q.x, y = q.y, z = q.z;
		out[0] = (1 - 2 * (y * y + z * z)) * v[0] + 2 * (x * y - w * z) * v[1] + 2 * (x * z + w * y) * v[2];
		out[1] = 2 * (x * y + w * z) * v[0] + (1 - 2 * (x * x + z * z)) * v[1] + 2 * (y * z - w * x) * v[2];
		out[2] = 2 * (x * z - w * y) * v[0] + 2 * (y * z + w * x) * v[1] + (1 - 2 * (x * x + y * y)) * v[2];
	}

	// Row-vector 3x3 inverse; false when too close to singular to trust
	static bool invert3(const float a[3][3], float out[3][3])
	{
		float det = a[0][0] * (a[1][1] * a[2][2] - a[1][2] * a[2][1])
			- a[0][1] * (a[1][0] * a[2][2] - a[1][2] * a[2][0])
			+ a[0][2] * (a[1][0] * a[2][1] - a[1][1] * a[2][0]);
		if (fabsf(det) < 0.05f)
			return false;
		float id = 1.0f / det;
		out[0][0] = (a[1][1] * a[2][2] - a[1][2] * a[2][1]) * id;
		out[0][1] = (a[0][2] * a[2][1] - a[0][1] * a[2][2]) * id;
		out[0][2] = (a[0][1] * a[1][2] - a[0][2] * a[1][1]) * id;
		out[1][0] = (a[1][2] * a[2][0] - a[1][0] * a[2][2]) * id;
		out[1][1] = (a[0][0] * a[2][2] - a[0][2] * a[2][0]) * id;
		out[1][2] = (a[0][2] * a[1][0] - a[0][0] * a[1][2]) * id;
		out[2][0] = (a[1][0] * a[2][1] - a[1][1] * a[2][0]) * id;
		out[2][1] = (a[0][1] * a[2][0] - a[0][0] * a[2][1]) * id;
		out[2][2] = (a[0][0] * a[1][1] - a[0][1] * a[1][0]) * id;
		return true;
	}

	static D3DMATRIX multiply(const D3DMATRIX& a, const D3DMATRIX& b)
	{
		D3DMATRIX r;
		for (int i = 0; i < 4; i++)
			for (int j = 0; j < 4; j++)
				r.m[i][j] = a.m[i][0] * b.m[0][j] + a.m[i][1] * b.m[1][j] + a.m[i][2] * b.m[2][j] + a.m[i][3] * b.m[3][j];
		return r;
	}

	// One vertex buffer of a blend part: its contents as loaded, what was last written,
	// the bone matrices that produced it, and which character last drew it.
	//
	// Drawing is deferred, so a buffer holds one pose for the whole frame. When two
	// characters share a model (the ending's crowd), it is put back to its original
	// vertices for that frame and the next, so they all draw as the game would.
	struct BufferState
	{
		std::vector<uint8_t> pristine;
		std::vector<uint8_t> written;
		std::vector<D3DMATRIX> matrices;
		uint64_t frame = 0;
		const uint8_t* owner = nullptr;
		bool sharedThisFrame = false;
		bool sharedLastFrame = false;
	};
	inline static std::unordered_map<IDirect3DVertexBuffer9*, BufferState> buffers;
	inline static std::vector<uint8_t> scratch;

	// game_main stores the frame's start time here once per loop
	inline static uint64_t* frameStartTime = nullptr;

	// The character disp_body is drawing, set for the duration of the call
	inline static uint8_t* curRobMotion = nullptr;
	inline static uint8_t* curCharaTbl = nullptr;

	inline static uintptr_t RobMotion_get_matrix_Addr = 0;
	static D3DMATRIX* get_matrix(uint8_t* robMotion, int bone)
	{
		using fn_t = D3DMATRIX* (__thiscall*)(uint8_t*, int);
		return reinterpret_cast<fn_t>(RobMotion_get_matrix_Addr)(robMotion, bone);
	}

	inline static uint8_t* xmtsets = nullptr;   // XMTSET array, 0x48 bytes each

	// Rewrites the bind positions and normals in out (a copy of pristine) so that the
	// game's linear blend of mats lands each vertex on its dual quaternion position
	static void skin_vertices(const uint8_t* pristine, uint8_t* out, uint32_t vertexCount, uint32_t stride,
		int weightCount, bool hasNormal, int normalOffset, const std::vector<D3DMATRIX>& mats)
	{
		int boneCount = int(mats.size());
		Quat rq[6], dq[6];
		for (int b = 0; b < boneCount; b++)
		{
			rq[b] = to_quat(mats[b]);
			Quat t = { 0, mats[b]._41, mats[b]._42, mats[b]._43 };
			Quat d = mul(t, rq[b]);
			dq[b] = { d.w * 0.5f, d.x * 0.5f, d.y * 0.5f, d.z * 0.5f };
		}

		for (uint32_t v = 0; v < vertexCount; v++)
		{
			uint8_t* vtx = out + v * stride;
			const float* src = reinterpret_cast<const float*>(pristine + v * stride);

			float w[6];
			float last = 1.0f;
			for (int k = 0; k < weightCount; k++)
			{
				w[k] = src[3 + k];
				last -= w[k];
			}
			w[weightCount] = last;

			int pivot = 0;
			for (int k = 1; k < boneCount; k++)
				if (w[k] > w[pivot])
					pivot = k;

			Quat r = { 0, 0, 0, 0 }, d = { 0, 0, 0, 0 };
			float A[3][3] = {}, B[3] = {};
			for (int k = 0; k < boneCount; k++)
			{
				const Quat& q = rq[k];
				float sign = (q.w * rq[pivot].w + q.x * rq[pivot].x + q.y * rq[pivot].y + q.z * rq[pivot].z) < 0 ? -w[k] : w[k];
				r.w += sign * q.w; r.x += sign * q.x; r.y += sign * q.y; r.z += sign * q.z;
				d.w += sign * dq[k].w; d.x += sign * dq[k].x; d.y += sign * dq[k].y; d.z += sign * dq[k].z;
				for (int i = 0; i < 3; i++)
				{
					for (int j = 0; j < 3; j++)
						A[i][j] += w[k] * mats[k].m[i][j];
					B[i] += w[k] * mats[k].m[3][i];
				}
			}
			float n = sqrtf(r.w * r.w + r.x * r.x + r.y * r.y + r.z * r.z);
			if (n < 1e-6f)
				continue;
			r = { r.w / n, r.x / n, r.y / n, r.z / n };
			d = { d.w / n, d.x / n, d.y / n, d.z / n };

			float invA[3][3];
			if (!invert3(A, invA))
				continue;

			// translation of the blended dual quaternion: 2 * d * conjugate(r)
			Quat t = mul(d, Quat{ r.w, -r.x, -r.y, -r.z });
			float target[3];
			rotate(r, src, target);
			target[0] += 2 * t.x; target[1] += 2 * t.y; target[2] += 2 * t.z;

			float rel[3] = { target[0] - B[0], target[1] - B[1], target[2] - B[2] };
			float* pos = reinterpret_cast<float*>(vtx);
			for (int j = 0; j < 3; j++)
				pos[j] = rel[0] * invA[0][j] + rel[1] * invA[1][j] + rel[2] * invA[2][j];

			if (hasNormal)
			{
				const float* srcN = reinterpret_cast<const float*>(pristine + v * stride + normalOffset);
				float nd[3];
				rotate(r, srcN, nd);
				// left unnormalised: the game's blend multiplies it by A, giving back the
				// unit length dual quaternion normal whether or not the shader renormalises
				float* dstN = reinterpret_cast<float*>(vtx + normalOffset);
				for (int j = 0; j < 3; j++)
					dstN[j] = nd[0] * invA[0][j] + nd[1] * invA[1][j] + nd[2] * invA[2][j];
			}
		}
	}

	static void write(IDirect3DVertexBuffer9* vb, BufferState& state, const std::vector<uint8_t>& data)
	{
		uint8_t* dst = nullptr;
		if (FAILED(vb->Lock(0, UINT(data.size()), reinterpret_cast<void**>(&dst), 0)))
			return;
		memcpy(dst, data.data(), data.size());
		vb->Unlock();
		state.written = data;
	}

	static void restore(IDirect3DVertexBuffer9* vb, BufferState& state)
	{
		if (!state.pristine.empty() && state.written != state.pristine)
			write(vb, state, state.pristine);
		state.matrices.clear();
	}

	// mats empty: the part can't be rewritten this time and draws as the game would
	static void rewrite_buffer(IDirect3DVertexBuffer9* vb, uint32_t size, uint32_t fvf, uint32_t stride,
		const std::vector<D3DMATRIX>& mats)
	{
		int position = fvf & D3DFVF_POSITION_MASK;
		if (position < D3DFVF_XYZB1 || position > D3DFVF_XYZB4 || (fvf & (D3DFVF_LASTBETA_UBYTE4 | D3DFVF_LASTBETA_D3DCOLOR)))
			return;
		int weightCount = (position - D3DFVF_XYZB1) / 2 + 1;

		auto& state = buffers[vb];
		uint64_t frame = *frameStartTime;
		if (state.frame != frame)
		{
			state.sharedLastFrame = state.sharedThisFrame;
			state.sharedThisFrame = false;
			state.frame = frame;
			state.owner = curRobMotion;

			// A buffer that no longer holds what was written last has been reloaded
			uint8_t* data = nullptr;
			if (FAILED(vb->Lock(0, size, reinterpret_cast<void**>(&data), D3DLOCK_READONLY)))
				return;
			if (state.written.size() != size || memcmp(state.written.data(), data, size) != 0)
			{
				state.pristine.assign(data, data + size);
				state.written = state.pristine;
				state.matrices.clear();
			}
			vb->Unlock();
		}
		else if (state.owner != curRobMotion)
			state.sharedThisFrame = true;

		if (state.sharedThisFrame || state.sharedLastFrame || int(mats.size()) != weightCount + 1)
		{
			restore(vb, state);
			return;
		}

		if (state.matrices.size() == mats.size() && memcmp(state.matrices.data(), mats.data(), mats.size() * sizeof(D3DMATRIX)) == 0)
			return;
		state.matrices = mats;

		scratch = state.pristine;
		skin_vertices(state.pristine.data(), scratch.data(), size / stride, stride, weightCount,
			(fvf & D3DFVF_NORMAL) != 0, 12 + 4 * weightCount, mats);
		write(vb, state, scratch);
	}

	static void process(uint32_t objectId)
	{
		auto* tbl = curCharaTbl;
		int partCount = *reinterpret_cast<int16_t*>(tbl + 0x4);
		int slotCount = *reinterpret_cast<int16_t*>(tbl + 0x6);
		auto* parts = *reinterpret_cast<BlendPart**>(tbl + 0xC);
		auto* slots = *reinterpret_cast<int16_t**>(tbl + 0x10);
		auto* invBind = *reinterpret_cast<D3DMATRIX**>(tbl + 0x18);
		if (!parts || !slots || !invBind)
			return;

		const BlendPart* part = nullptr;
		for (int p = 0; p < partCount; p++)
			if (parts[p].object_id == objectId)
				part = &parts[p];
		if (!part || part->bone_count < 1 || part->bone_count > 6)
			return;

		// Bone space matrices, without the base matrix disp_body multiplies on, so every
		// pass (main view, reflections, shadow) blends the same rewritten vertices. Parts
		// on the hair physics bones (0x8000) or on a scaled bone, which dual quaternions
		// can't carry, are left as the game draws them.
		static std::vector<D3DMATRIX> mats;
		mats.clear();
		for (int k = 0; k < part->bone_count; k++)
		{
			int bone = part->bones[k];
			int slot = -1;
			for (int s = 0; s < slotCount && bone >= 0; s++)
				if (slots[s] == bone)
					slot = s;
			D3DMATRIX* world = bone >= 0 ? get_matrix(curRobMotion, bone) : nullptr;
			if (slot < 0 || !world)
			{
				mats.clear();
				break;
			}
			D3DMATRIX m = multiply(invBind[slot], *world);
			bool unitScale = true;
			for (int i = 0; i < 3; i++)
				unitScale &= fabsf(m.m[i][0] * m.m[i][0] + m.m[i][1] * m.m[i][1] + m.m[i][2] * m.m[i][2] - 1.0f) < 0.02f;
			if (!unitScale)
			{
				mats.clear();
				break;
			}
			mats.push_back(m);
		}

		uint8_t* xmt = xmtsets + 0x48 * (objectId >> 16);
		uint32_t objIndex = objectId & 0xFFFF;
		if (objIndex >= *reinterpret_cast<uint32_t*>(xmt + 0xC))
			return;
		uint8_t* objTbl = **reinterpret_cast<uint8_t***>(xmt + 0x20);
		if (!objTbl)
			return;
		uint8_t* obj = objTbl + objIndex * Object_Size;
		auto** vbs = *reinterpret_cast<IDirect3DVertexBuffer9***>(obj + 0x8);
		uint8_t* header = *reinterpret_cast<uint8_t**>(obj + 0x18);
		uint8_t* formats = *reinterpret_cast<uint8_t**>(obj + 0x30);
		if (!vbs || !header || !formats)
			return;

		int formatCount = *reinterpret_cast<int*>(header + 0x24);
		int vbIndex = 0;
		for (int f = 0; f < formatCount; f++)
		{
			uint8_t* fmt = formats + f * VtxFormat_Size;
			int streams = *reinterpret_cast<int*>(fmt + 0x0);
			uint32_t size = *reinterpret_cast<uint32_t*>(fmt + 0x1C);
			uint32_t fvf = *reinterpret_cast<uint32_t*>(fmt + 0x20);
			uint32_t stride = *reinterpret_cast<uint32_t*>(fmt + 0x24);
			if (streams == 1 && vbs[vbIndex] && stride && size)
				rewrite_buffer(vbs[vbIndex], size, fvf, stride, mats);
			vbIndex += streams;
		}
	}

	inline static SafetyHookInline DrawObjectVertexBlend_hook = {};
	static void __cdecl DrawObjectVertexBlend_dest(uint32_t objectId, int a2, int a3, int a4, D3DMATRIX* matrices, uint32_t count)
	{
		if (curRobMotion && curCharaTbl && objectId != 0xFFFFFFFF)
			process(objectId);
		DrawObjectVertexBlend_hook.ccall(objectId, a2, a3, a4, matrices, count);
	}

	// Skinning alone can't keep the male mesh's shoulder round once the arm goes above
	// horizontal: its upper arm is a rigid part, joined to the chest by a narrow band of
	// blended vertices, and the top of the rigid part swings into that band. A real
	// shoulder raises the collarbone with the arm, about a third of any lift above
	// horizontal, and his mesh needs that. Each collarbone (kata_*_n_x) of a male rig
	// is lifted by a third of its upper arm's elevation, measured from the pose drawn
	// last frame. The arm's IK is solved after the collarbone, so the hand still reaches
	// the motion's target.
	static constexpr int MaleRigSet = 3;
	static constexpr float GirdleShare = 1.0f / 3.0f;
	static constexpr int Chain_Size = 0x350;
	static constexpr int Chain_Name = 0x40;
	static constexpr int Chain_Rotate = 0x2E8;

	struct Lift
	{
		uint8_t* node;
		const char* name;
		float angle;
		uint64_t frame;
	};
	inline static std::vector<Lift> lifts;
	inline static uint64_t latestLiftFrame = 0;
	inline static uint64_t previousLiftFrame = 0;

	inline static uint8_t** bonedata = nullptr;     // Common\bone.bin, ST_BoneData array at its start
	inline static D3DMATRIX** matrixStackTop = nullptr;

	// Male rig bones by name, from its kdata: mune_jnt, then per side kata_*_n_x and ude_*_jnt
	inline static int maleBones[5] = { -2 };
	static const char* const MaleBoneNames[5];

	static uint8_t* male_kdata()
	{
		uint8_t* base = *bonedata;
		return base + *reinterpret_cast<uint32_t*>(base + MaleRigSet * 0x10 + 0x8);
	}

	static void measure_arm_lift(uint8_t* robMotion)
	{
		uint8_t* work = robMotion + 0x58;
		if (*reinterpret_cast<uint8_t**>(work + 0x18) != male_kdata())
			return;
		uint8_t* chain = *reinterpret_cast<uint8_t**>(work + 0x1C);
		if (!chain)
			return;

		if (maleBones[0] == -2)
		{
			uint8_t* base = *bonedata;
			int count = *reinterpret_cast<uint16_t*>(base + MaleRigSet * 0x10 + 0x2);
			for (int n = 0; n < 5; n++)
			{
				maleBones[n] = -1;
				for (int b = 0; b < count; b++)
					if (strcmp(reinterpret_cast<const char*>(base + *reinterpret_cast<uint32_t*>(male_kdata() + b * 0x38)), MaleBoneNames[n]) == 0)
						maleBones[n] = b;
			}
		}
		for (int b : maleBones)
			if (b < 0)
				return;

		uint64_t frame = *frameStartTime;
		if (frame != latestLiftFrame)
		{
			previousLiftFrame = latestLiftFrame;
			latestLiftFrame = frame;
		}

		auto* chest = reinterpret_cast<D3DMATRIX*>(chain + maleBones[0] * Chain_Size);
		for (int side = 0; side < 2; side++)
		{
			uint8_t* kata = chain + maleBones[1 + side * 2] * Chain_Size;
			auto* arm = reinterpret_cast<D3DMATRIX*>(chain + maleBones[2 + side * 2] * Chain_Size);
			// elevation: the upper arm's bone axis against the chest's up axis
			float dot = 0, la = 0, lc = 0;
			for (int i = 0; i < 3; i++)
			{
				dot += arm->m[0][i] * chest->m[0][i];
				la += arm->m[0][i] * arm->m[0][i];
				lc += chest->m[0][i] * chest->m[0][i];
			}
			float elevation = asinf(std::clamp(dot / sqrtf(la * lc), -1.0f, 1.0f));
			// a positive Y rotation lifts the right collarbone and lowers the left
			float angle = std::max(elevation, 0.0f) * GirdleShare * (side == 0 ? -1.0f : 1.0f);

			auto it = std::find_if(lifts.begin(), lifts.end(), [kata](const Lift& l) { return l.node == kata; });
			if (it == lifts.end())
				it = lifts.insert(lifts.end(), Lift{ kata, MaleBoneNames[1 + side * 2], 0, 0 });
			it->angle = angle;
			it->frame = frame;
		}
	}

	// sub_51A5F0 evaluates an FK node's channels and applies translate, rotate (x first,
	// then y, then z) and scale to the matrix stack. Adding a to the y rotation is the
	// same as putting Rx(x) * Ry(a) * Rx(-x) in front of what it applied.
	inline static SafetyHookInline CalcFkNode_hook = {};
	static void __cdecl CalcFkNode_dest(uint8_t* node, float time)
	{
		CalcFkNode_hook.ccall(node, time);
		for (const Lift& l : lifts)
		{
			if (l.node != node || l.angle == 0 || (l.frame != latestLiftFrame && l.frame != previousLiftFrame))
				continue;
			// the work this entry was measured on may have been freed and its memory reused
			auto* name = *reinterpret_cast<const char* const*>(node + Chain_Name);
			if (!name || strcmp(name, l.name) != 0)
				continue;

			float x = reinterpret_cast<const float*>(node + Chain_Rotate)[0];
			float cx = cosf(x), sx = sinf(x), ca = cosf(l.angle), sa = sinf(l.angle);
			// row-vector Rx(x), Ry(a), Rx(-x)
			const float rx[3][3] = { { 1, 0, 0 }, { 0, cx, sx }, { 0, -sx, cx } };
			const float ry[3][3] = { { ca, 0, -sa }, { 0, 1, 0 }, { sa, 0, ca } };
			const float rxi[3][3] = { { 1, 0, 0 }, { 0, cx, -sx }, { 0, sx, cx } };
			float t[3][3] = {}, c[3][3] = {};
			for (int i = 0; i < 3; i++)
				for (int j = 0; j < 3; j++)
					for (int k = 0; k < 3; k++)
						t[i][j] += rx[i][k] * ry[k][j];
			for (int i = 0; i < 3; i++)
				for (int j = 0; j < 3; j++)
					for (int k = 0; k < 3; k++)
						c[i][j] += t[i][k] * rxi[k][j];

			D3DMATRIX& top = **matrixStackTop;
			float rows[3][4];
			for (int i = 0; i < 3; i++)
				for (int j = 0; j < 4; j++)
					rows[i][j] = c[i][0] * top.m[0][j] + c[i][1] * top.m[1][j] + c[i][2] * top.m[2][j];
			for (int i = 0; i < 3; i++)
				for (int j = 0; j < 4; j++)
					top.m[i][j] = rows[i][j];
			break;
		}
	}

	inline static SafetyHookInline disp_body_hook = {};
	static void __cdecl disp_body_dest(uint8_t* robMotion, uint8_t* tbl, D3DMATRIX* overrides)
	{
		measure_arm_lift(robMotion);
		curRobMotion = robMotion;
		curCharaTbl = tbl;
		disp_body_hook.ccall(robMotion, tbl, overrides);
		curRobMotion = curCharaTbl = nullptr;
	}

	inline static SafetyHookInline disp_body_texchg_hook = {};
	static void __cdecl disp_body_texchg_dest(uint8_t* robMotion, uint8_t* tbl, D3DMATRIX* overrides, void* textures, char flag)
	{
		measure_arm_lift(robMotion);
		curRobMotion = robMotion;
		curCharaTbl = tbl;
		disp_body_texchg_hook.ccall(robMotion, tbl, overrides, textures, flag);
		curRobMotion = curCharaTbl = nullptr;
	}

public:
	std::string_view description() override
	{
		return "DualQuaternionSkinning";
	}

	bool validate() override
	{
		return Settings::DualQuaternionSkinning && Settings::AllowMalePassengers;
	}

	void declare_settings() override
	{
		Settings::DualQuaternionSkinning.needs_restart();
		Settings::DualQuaternionSkinning.hidden(true);
	}

	bool apply() override
	{
		RobMotion_get_matrix_Addr = reinterpret_cast<uintptr_t>(Module::exe_ptr(0xF1EC0));
		xmtsets = Module::exe_ptr<uint8_t>(0x3C2800);
		frameStartTime = Module::exe_ptr<uint64_t>(0x3D2690);
		bonedata = Module::exe_ptr<uint8_t*>(0x44D974);
		matrixStackTop = Module::exe_ptr<D3DMATRIX*>(0x49B564);

		constexpr int CalcFkNode_Addr = 0x11A5F0;
		CalcFkNode_hook = safetyhook::create_inline(Module::exe_ptr(CalcFkNode_Addr), CalcFkNode_dest);

		constexpr int DrawObjectVertexBlend_Internal_Addr = 0x5580;
		constexpr int disp_body_Addr = 0x113E90;
		constexpr int disp_body_texchg_Addr = 0x114280;
		DrawObjectVertexBlend_hook = safetyhook::create_inline(Module::exe_ptr(DrawObjectVertexBlend_Internal_Addr), DrawObjectVertexBlend_dest);
		disp_body_hook = safetyhook::create_inline(Module::exe_ptr(disp_body_Addr), disp_body_dest);
		disp_body_texchg_hook = safetyhook::create_inline(Module::exe_ptr(disp_body_texchg_Addr), disp_body_texchg_dest);

		return DrawObjectVertexBlend_hook && disp_body_hook && disp_body_texchg_hook && CalcFkNode_hook;
	}

	static DualQuaternionSkinning instance;
};
const char* const DualQuaternionSkinning::MaleBoneNames[5] = { "mune_jnt", "kata_l_n_x", "ude_l_jnt", "kata_r_n_x", "ude_r_jnt" };
DualQuaternionSkinning DualQuaternionSkinning::instance;
