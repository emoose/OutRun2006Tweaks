#include "pch.hpp"

#include <span>

namespace Settings
{
	Setting<bool> FixFullPedalChecks{ "Bugfixes", "FixFullPedalChecks", true,
		"Fixes certain effects in the game like backfiring which tried to check if pedal/trigger is being fully pressed "
		"(vanilla DirectInput wouldn't return a high enough value to register, this just nudges it toward the value being checked)." };

	Setting<bool> FixPegasusClopping{ "Bugfixes", "FixPegasusClopping", true,
		"Fixes looping clop sound effect remaining active through the session." };
	Setting<bool> FixC2CRankings{ "Bugfixes", "FixC2CRankings", true,
		"Fixes C2C scoreboard rankings not updating due to incomplete anti-piracy checks." };
	Setting<bool> PreventDESTSaveCorruption{ "Bugfixes", "PreventDESTSaveCorruption", true,
		"Prevents the \"DEST\" save corruption caused by remapping controls with many devices connected." };
	Setting<bool> FixLensFlarePath{ "Bugfixes", "FixLensFlarePath", true,
		"Game tries to load in lens flare data from common/, but the game files have it inside media/, causing lens flare "
		"not to be drawn. If lens flare is still present inside media/ then this will just patch game to load it from there instead." };
	Setting<int> FixIncorrectShading{ "Bugfixes", "FixIncorrectShading", 1,
		"Fixes incorrect shading on cutscene characters & certain stage models.\n"
		"Full should be most console accurate but increases number of draw calls.\n"
		"Cheap needs less draw calls but might not be as accurate.",
		{ "Disabled", "Full", "Cheap" } };
	Setting<bool> FixSpecularSign{ "Bugfixes", "FixSpecularSign", true,
		"Fixes the car shine: the specular highlights were worked out for the side of the car facing away from the light, "
		"so they rarely showed. Also lets mesh materials (the F50's rear grille) mask their highlight with the mesh pattern, "
		"as the arcade does." };
	Setting<bool> FixRevLightGlow{ "Bugfixes", "FixRevLightGlow", true,
		"Draws the lit REV light with an additive glow, as the Xbox versions do, instead of a solid red disc." };
	Setting<bool> FixParticleRendering{ "Bugfixes", "FixParticleRendering", true,
		"Fixes rendering of grass & gravel particles to match up with the console versions, and fixes issue with fireworks on Metropolis." };
	Setting<bool> HideOnlineSigninText{ "Bugfixes", "HideOnlineSigninText", false,
		"Hides text related to the formerly-defunct online service." };
	Setting<bool> FixRightSideBunkiAnimations{ "Bugfixes", "FixRightSideBunkiAnimations", true,
		"Fixes animation models being inverted when taking right side of bunki/highway." };
}

class FixRightSideBunkiAnimations : public Hook
{
	// When heading through bunki on right side certain animations become inverted, with backside vertices appearing in front
	// These anims are normally setup for playing on left side, for the right side the game has to invert some matrices for them
	// However it also sets a flag on the model for the anim too, the purpose of the flag is unknown
	// With the flag set PutModel will cause D3DRS_CULLMODE to be set to D3DCULL_CCW, forcing backside vertices to become culled
	// This sounds like it should be correct, but somehow this causes the vertices issue above...
	// 
	// Fortunately removing the flag from being setup seems to remedy this (though it would be nice to know the true reason why)
public:
	std::string_view description() override
	{
		return "FixRightSideBunkiAnimations";
	}

	void declare_settings() override
	{
		Settings::FixRightSideBunkiAnimations.watch([this] { apply(); });
	}

	bool apply() override
	{
		// The flag is set as each rendition object loads, so putting the code
		// back takes effect from the next stage load.
		constexpr int LoadBranchRenditionObject_SetsCCWFlag_PatchAddr = 0x4F6DC;
		static TogglePatch patch = TogglePatch::nop(Module::exe_ptr(LoadBranchRenditionObject_SetsCCWFlag_PatchAddr), 7);
		patch.set(Settings::FixRightSideBunkiAnimations);

		return true;
	}

	static FixRightSideBunkiAnimations instance;
};
FixRightSideBunkiAnimations FixRightSideBunkiAnimations::instance;

class FixParticleRendering : public Hook
{
	// Code for rendering grass particles is same as Xbox ver, which scales some vertices based on screen resolution
	// However in Xbox ver the variable it uses for the screen res is actually resolution / 2, but on PC the variable used is the full resolution
	// This causes grass particles not to display properly on PC, usually being rendered out of view
	// (Possibly other particles too which seem to use similar scaling code - but only the code for grass particles is hooked here)
	// Fortunately the fix is simple, just divide the values calculated by the function by 2
	inline static SafetyHookMid midhook{};
	static void destination(SafetyHookContext& ctx)
	{
		float ptcl_size;
		__asm
		{
			fstp [ptcl_size]
		}

		float* esp_1C = (float*)(ctx.esp + 0x1C); // based on width
		float* esp_18 = (float*)(ctx.esp + 0x18); // based on height

		float mult = 0.5f;

		*esp_1C = *esp_1C * mult;
		*esp_18 = *esp_18 * mult;
		ptcl_size = ptcl_size * mult;

		__asm
		{
			fld [ptcl_size]
		}
	}

	// Fix metropolis firework texture issue (https://github.com/emoose/OutRun2006Tweaks/issues/52)
	// DispStage tries to draw object 0x630001, but since no CollNode list is passed it uses default CollNode 0, which likely causes road barriers to get drawn
	// We'll fix this by making it draw stage object with CollNode list used by DrawDistanceBehind = 2 instead
	// This seems to let it draw the fireworks properly, though this is a little hacky
	// I'm not really sure if there's any other way to fix it, seems that a CollNode array is required for it to draw model correctly...
	inline static SafetyHookMid midhook_fireworks{};
	static void destination_fireworks(SafetyHookContext& ctx)
	{
		static uint16_t DrawDistBehind_equals_2_CollNodes[] = 
		{ 0, 4, 5, 6, 7, 0xB, 0xC, 0xD, 0xE, 0x12, 0x13, 0x14, 0x15, 0x1A, 0x1B, 0x1F, 0x20, 0x21, 0xFFFF };

		Game::DrawObject_Internal(0x001a000a, 0, DrawDistBehind_equals_2_CollNodes, 0, -1, 0);

		ctx.eip = (uintptr_t)Module::exe_ptr(0x4E190);
	}

public:
	std::string_view description() override
	{
		return "FixParticleRendering";
	}

	bool validate() override
	{
		return Settings::FixParticleRendering;
	}

	void declare_settings() override
	{
		Settings::FixParticleRendering.needs_restart();
	}

	bool apply() override
	{
		constexpr int particle_draw_rect2_HookAddr = 0x19009;
		midhook = safetyhook::create_mid(Module::exe_ptr(particle_draw_rect2_HookAddr), destination);

		constexpr int DispStage_HookAddr = 0x4E179;
		midhook_fireworks = safetyhook::create_mid(Module::exe_ptr(DispStage_HookAddr), destination_fireworks);

		return !!midhook;
	}

	static FixParticleRendering instance;
};
FixParticleRendering FixParticleRendering::instance;
																							
// Materials with the M_MA_DOUBLESIDE_LIGHTING attribute (cutscene characters, tree
// billboards and other stage models) light both faces. The arcade uses OpenGL two-sided
// lighting for these: each triangle is lit as a front or back face depending on which way
// it faces on screen, the back face with the normal negated. The game's vs_2_0 shaders have
// no back colour, and its VSULT_TWOSIDE_* lighting fragments only hold the back face half,
// so every face is lit as if seen from behind.
//
// Each two-sided draw is split in two to match, culling picking the faces for each pass:
// back faces with the game's own shader, then front faces with a copy of it built from the
// matching VSULT_DOUBLE_* fragment.
//
// This relies on the winding, which PC models have wrong in some places for some reason,
// seems when their strips were rebuilt from the Xbox ones,  a few triangles came out reversed 
// (the male driver's collar in the endings), lighting them as back faces while they face the camera.
//
// The first time a two-sided range is drawn its triangles are checked against their vertex
// normals, and if a few point clearly the other way it's drawn from a triangle list with
// those reversed. Tree billboards have normals that don't follow their faces at all, so
// a range is only changed when such triangles are a small minority of it.
//
// The older FixIncorrectShading fix that changed TWOSIDE shading into DOUBLESIDE is also
// included as a "Cheap" option, where the split draw isn't ideal (or where we want to compare with
// the old fix)
class FixIncorrectShading : public Hook
{
	// VsUnit_Lighting: 0 DOUBLE_LAMBERT, 1 DOUBLE_SPECULAR, 2 TWOSIDE_LAMBERT, 3 TWOSIDE_SPECULAR
	static constexpr int VsUnitLighting_Addr = 0x33F044;
	static constexpr std::pair<int, int> TwoSideToFront[] = { { 3, 1 }, { 2, 0 } };

	static constexpr int CreateVertexShader_Return_Addr = 0xF5C0; // in sub_40F4E0, after the call
	static constexpr int StoreIndexBuffer_Addr = 0x2E759;         // in ReadObjectFile, new buffer in esi
	static constexpr int SetMaterialStructure_Addr = 0x8C80;
	static constexpr int DrawIndexedPrimitive_CallAddrs[] = { 0x495B, 0x5ECF }; // PutModel, DrawStoredModel_Internal
	static constexpr int DrawEntry_InvertModel_Offset = 0x34;
	static constexpr int Material_Attrib_Offset = 4;
	static constexpr uint32_t MatAttrib_TwoSideLighting = 0x04; // the bit vsDecideShaderCombination picks TWOSIDE on

	// A triangle is reversed when its face normal and summed vertex normal are further
	// apart than 120 degrees; the collar's are all past 150.
	static constexpr float ReversedCos = -0.5f;
	static constexpr int MaxReversedPercent = 25;

	// The game's two-sided shader -> its front face copy.
	inline static std::unordered_map<IDirect3DVertexShader9*, IDirect3DVertexShader9*> FrontShaders;

	struct FixedRange
	{
		D3DPRIMITIVETYPE type;
		INT baseVertex;
		UINT startIndex;
		UINT primitiveCount;
		IDirect3DIndexBuffer9* list; // nullptr when the range needs no change
		UINT triangles;
	};
	inline static std::unordered_map<IDirect3DIndexBuffer9*, std::vector<FixedRange>> FixedRanges;

	// Set for each material just before it's drawn. Mirrored models flip which winding
	// counts as front, as ChangeMatAttribute does for single-sided materials.
	inline static bool MaterialTwoSided = false;
	inline static bool ModelMirrored = false;

	// A fragment's tokens without its version token and end marker, as Sumo_ShaderCombine
	// copies them into a shader.
	// The table is read when a model's shaders are joined as it loads.
	static void ApplyCheap()
	{
		auto** table = Module::exe_ptr<const uint32_t*>(VsUnitLighting_Addr);
		static TogglePatch lambertPatch = TogglePatch::value(&table[2], table[0]);
		static TogglePatch specularPatch = TogglePatch::value(&table[3], table[1]);

		const bool enable = Settings::FixIncorrectShading == 2;
		lambertPatch.set(enable);
		specularPatch.set(enable);
	}

	static std::span<const uint32_t> FragmentBody(int entry)
	{
		const uint32_t* fragment = *Module::exe_ptr<const uint32_t*>(VsUnitLighting_Addr + entry * 4);
		size_t count = 0;
		while (fragment[1 + count] != 0x0000FFFF)
			count++;
		return { fragment + 1, count };
	}

	// Every joined vertex shader is created here, with its tokens in ebp and the slot it was
	// written to in esi. A slot can be handed a pointer a released shader used before, so any
	// copy kept for that pointer goes first.
	inline static SafetyHookMid CreateVertexShader_hook{};
	static void CreateVertexShader_dest(SafetyHookContext& ctx)
	{
		if (FAILED(HRESULT(ctx.eax)))
			return;

		IDirect3DVertexShader9* shader = *reinterpret_cast<IDirect3DVertexShader9**>(ctx.esi);
		if (auto it = FrontShaders.find(shader); it != FrontShaders.end())
		{
			it->second->Release();
			FrontShaders.erase(it);
		}

		if (Settings::FixIncorrectShading != 1)
			return;

		const uint32_t* tokens = reinterpret_cast<const uint32_t*>(ctx.ebp);
		size_t count = 0;
		while (tokens[count] != 0x0000FFFF)
			count++;
		const std::span<const uint32_t> code(tokens, count + 1);

		for (const auto& [twoSide, single] : TwoSideToFront)
		{
			const std::span<const uint32_t> back = FragmentBody(twoSide);
			auto at = std::search(code.begin(), code.end(), back.begin(), back.end());
			if (at == code.end())
				continue;

			const std::span<const uint32_t> front = FragmentBody(single);
			std::vector<uint32_t> frontCode(code.begin(), at);
			frontCode.insert(frontCode.end(), front.begin(), front.end());
			frontCode.insert(frontCode.end(), at + back.size(), code.end());

			IDirect3DVertexShader9* frontShader = nullptr;
			if (SUCCEEDED(Game::D3DDevice()->CreateVertexShader(reinterpret_cast<const DWORD*>(frontCode.data()), &frontShader)))
				FrontShaders[shader] = frontShader;
			else
				spdlog::error("FixIncorrectShading: front face copy of a two-sided shader failed to create");
			return;
		}
	}

	// A new model index buffer can reuse the pointer of one released earlier.
	inline static SafetyHookMid StoreIndexBuffer_hook{};
	static void StoreIndexBuffer_dest(SafetyHookContext& ctx)
	{
		auto it = FixedRanges.find(reinterpret_cast<IDirect3DIndexBuffer9*>(ctx.esi));
		if (it == FixedRanges.end())
			return;
		for (FixedRange& range : it->second)
			if (range.list)
				range.list->Release();
		FixedRanges.erase(it);
	}

	// SetMaterialStructure(TDrawEntry* in ecx, MaterialList* on the stack), at its entry.
	inline static SafetyHookMid SetMaterialStructure_hook{};
	static void SetMaterialStructure_dest(SafetyHookContext& ctx)
	{
		if (Settings::FixIncorrectShading != 1)
		{
			MaterialTwoSided = false;
			return;
		}

		const uint8_t* drawEntry = reinterpret_cast<const uint8_t*>(ctx.ecx);
		const uint8_t* material = *reinterpret_cast<const uint8_t**>(ctx.esp + 4);
		const uint32_t attrib = *reinterpret_cast<const uint32_t*>(material + Material_Attrib_Offset);

		MaterialTwoSided = (attrib & MatAttrib_TwoSideLighting) != 0;
		ModelMirrored = (drawEntry[DrawEntry_InvertModel_Offset] & 1) != 0;
	}

	// Locks a stream's whole vertex buffer for reading; the caller unlocks and releases it.
	struct LockedStream
	{
		IDirect3DVertexBuffer9* buffer = nullptr;
		const uint8_t* data = nullptr;
		UINT offset = 0;
		UINT stride = 0;
		UINT size = 0;

		bool lock(IDirect3DDevice9* device, UINT stream)
		{
			if (FAILED(device->GetStreamSource(stream, &buffer, &offset, &stride)) || !buffer || !stride)
				return false;
			D3DVERTEXBUFFER_DESC desc;
			void* p = nullptr;
			if (FAILED(buffer->GetDesc(&desc)) || FAILED(buffer->Lock(0, 0, &p, D3DLOCK_READONLY)))
				return false;
			data = static_cast<const uint8_t*>(p);
			size = desc.Size;
			return true;
		}

		~LockedStream()
		{
			if (!buffer)
				return;
			if (data)
				buffer->Unlock();
			buffer->Release();
		}

		const float* element(UINT vertex, WORD elementOffset) const
		{
			const size_t at = size_t(offset) + size_t(vertex) * stride + elementOffset;
			if (at + 12 > size)
				return nullptr;
			return reinterpret_cast<const float*>(data + at);
		}
	};

	// The range's triangles in their drawn winding, as a triangle list.
	static bool ReadTriangles(IDirect3DIndexBuffer9* indices, D3DPRIMITIVETYPE type, UINT startIndex,
		UINT primitiveCount, std::vector<uint16_t>& triangles)
	{
		if (type != D3DPT_TRIANGLESTRIP && type != D3DPT_TRIANGLELIST)
			return false;

		D3DINDEXBUFFER_DESC desc;
		if (FAILED(indices->GetDesc(&desc)) || desc.Format != D3DFMT_INDEX16)
			return false;

		const UINT count = type == D3DPT_TRIANGLESTRIP ? primitiveCount + 2 : primitiveCount * 3;
		if ((size_t(startIndex) + count) * 2 > desc.Size)
			return false;

		void* p = nullptr;
		if (FAILED(indices->Lock(startIndex * 2, count * 2, &p, D3DLOCK_READONLY)))
			return false;
		const uint16_t* idx = static_cast<const uint16_t*>(p);

		for (UINT i = 0; i < primitiveCount; i++)
		{
			uint16_t a, b, c;
			if (type == D3DPT_TRIANGLELIST)
				a = idx[i * 3], b = idx[i * 3 + 1], c = idx[i * 3 + 2];
			else if (i & 1)
				a = idx[i], b = idx[i + 2], c = idx[i + 1];
			else
				a = idx[i], b = idx[i + 1], c = idx[i + 2];

			if (a == b || b == c || a == c)
				continue;
			triangles.insert(triangles.end(), { a, b, c });
		}

		indices->Unlock();
		return true;
	}

	static FixedRange BuildFixedRange(IDirect3DDevice9* device, IDirect3DIndexBuffer9* indices,
		D3DPRIMITIVETYPE type, INT baseVertex, UINT startIndex, UINT primitiveCount)
	{
		FixedRange range{ type, baseVertex, startIndex, primitiveCount, nullptr, 0 };

		std::vector<uint16_t> triangles;
		if (!ReadTriangles(indices, type, startIndex, primitiveCount, triangles) || triangles.empty())
			return range;

		IDirect3DVertexDeclaration9* decl = nullptr;
		if (FAILED(device->GetVertexDeclaration(&decl)) || !decl)
			return range;
		D3DVERTEXELEMENT9 elements[MAXD3DDECLLENGTH + 1];
		UINT numElements = 0;
		const bool gotElements = SUCCEEDED(decl->GetDeclaration(elements, &numElements));
		decl->Release();
		if (!gotElements)
			return range;

		const D3DVERTEXELEMENT9* position = nullptr;
		const D3DVERTEXELEMENT9* normal = nullptr;
		for (UINT i = 0; i < numElements && elements[i].Stream != 0xFF; i++)
		{
			const D3DVERTEXELEMENT9& e = elements[i];
			if (e.UsageIndex != 0 || e.Type != D3DDECLTYPE_FLOAT3)
				continue;
			if (e.Usage == D3DDECLUSAGE_POSITION && !position)
				position = &e;
			else if (e.Usage == D3DDECLUSAGE_NORMAL && !normal)
				normal = &e;
		}
		if (!position || !normal)
			return range;

		LockedStream positionStream, normalStream;
		if (!positionStream.lock(device, position->Stream))
			return range;
		const LockedStream* normals = &positionStream;
		if (normal->Stream != position->Stream)
		{
			if (!normalStream.lock(device, normal->Stream))
				return range;
			normals = &normalStream;
		}

		size_t reversed = 0;
		std::vector<bool> reverse(triangles.size() / 3);
		for (size_t t = 0; t < reverse.size(); t++)
		{
			const float* p[3];
			const float* n[3];
			for (int k = 0; k < 3; k++)
			{
				const UINT vertex = UINT(INT(triangles[t * 3 + k]) + baseVertex);
				p[k] = positionStream.element(vertex, position->Offset);
				n[k] = normals->element(vertex, normal->Offset);
				if (!p[k] || !n[k])
					return range;
			}

			const float e1[3] = { p[1][0] - p[0][0], p[1][1] - p[0][1], p[1][2] - p[0][2] };
			const float e2[3] = { p[2][0] - p[0][0], p[2][1] - p[0][1], p[2][2] - p[0][2] };
			const float face[3] = { e1[1] * e2[2] - e1[2] * e2[1], e1[2] * e2[0] - e1[0] * e2[2], e1[0] * e2[1] - e1[1] * e2[0] };
			const float sum[3] = { n[0][0] + n[1][0] + n[2][0], n[0][1] + n[1][1] + n[2][1], n[0][2] + n[1][2] + n[2][2] };

			const float dot = face[0] * sum[0] + face[1] * sum[1] + face[2] * sum[2];
			const float lengths = std::sqrt((face[0] * face[0] + face[1] * face[1] + face[2] * face[2]) *
				(sum[0] * sum[0] + sum[1] * sum[1] + sum[2] * sum[2]));
			if (lengths > 0.f && dot < ReversedCos * lengths)
			{
				reverse[t] = true;
				reversed++;
			}
		}

		if (reversed == 0 || reversed * 100 > reverse.size() * MaxReversedPercent)
			return range;

		for (size_t t = 0; t < reverse.size(); t++)
			if (reverse[t])
				std::swap(triangles[t * 3 + 1], triangles[t * 3 + 2]);

		const UINT bytes = UINT(triangles.size() * sizeof(uint16_t));
		IDirect3DIndexBuffer9* list = nullptr;
		void* p = nullptr;
		if (FAILED(device->CreateIndexBuffer(bytes, 0, D3DFMT_INDEX16, D3DPOOL_MANAGED, &list, nullptr)))
			return range;
		if (FAILED(list->Lock(0, bytes, &p, 0)))
		{
			list->Release();
			return range;
		}
		memcpy(p, triangles.data(), bytes);
		list->Unlock();

		range.list = list;
		range.triangles = UINT(reverse.size());
		return range;
	}

	static const FixedRange& GetFixedRange(IDirect3DDevice9* device, IDirect3DIndexBuffer9* indices,
		D3DPRIMITIVETYPE type, INT baseVertex, UINT startIndex, UINT primitiveCount)
	{
		std::vector<FixedRange>& ranges = FixedRanges[indices];
		for (const FixedRange& range : ranges)
			if (range.type == type && range.baseVertex == baseVertex && range.startIndex == startIndex && range.primitiveCount == primitiveCount)
				return range;

		const FixedRange range = BuildFixedRange(device, indices, type, baseVertex, startIndex, primitiveCount);
		if (range.list)
			spdlog::debug("FixIncorrectShading: reversed wrongly wound triangles in a range of {} triangles", range.triangles);
		return ranges.emplace_back(range);
	}

	// Stands in for the model draw calls. A material with two-sided lighting is drawn with
	// culling off; with culling on only its front faces can show, so they get the front
	// shader alone.
	static HRESULT __stdcall DrawIndexedPrimitive_dest(IDirect3DDevice9* device, D3DPRIMITIVETYPE type,
		INT baseVertex, UINT minIndex, UINT numVertices, UINT startIndex, UINT primitiveCount)
	{
		if (!MaterialTwoSided || Settings::FixIncorrectShading != 1)
			return device->DrawIndexedPrimitive(type, baseVertex, minIndex, numVertices, startIndex, primitiveCount);

		IDirect3DVertexShader9* shader = nullptr;
		device->GetVertexShader(&shader);
		const auto it = shader ? FrontShaders.find(shader) : FrontShaders.end();
		if (it == FrontShaders.end())
		{
			if (shader)
				shader->Release();
			return device->DrawIndexedPrimitive(type, baseVertex, minIndex, numVertices, startIndex, primitiveCount);
		}

		IDirect3DIndexBuffer9* indices = nullptr;
		device->GetIndices(&indices);
		const FixedRange* fixed = indices ? &GetFixedRange(device, indices, type, baseVertex, startIndex, primitiveCount) : nullptr;
		if (fixed && !fixed->list)
			fixed = nullptr;

		if (fixed)
			device->SetIndices(fixed->list);
		auto draw = [&]
		{
			if (fixed)
				return device->DrawIndexedPrimitive(D3DPT_TRIANGLELIST, baseVertex, minIndex, numVertices, 0, fixed->triangles);
			return device->DrawIndexedPrimitive(type, baseVertex, minIndex, numVertices, startIndex, primitiveCount);
		};

		DWORD cullMode = D3DCULL_NONE;
		device->GetRenderState(D3DRS_CULLMODE, &cullMode);

		HRESULT result;
		if (cullMode != D3DCULL_NONE)
		{
			device->SetVertexShader(it->second);
			result = draw();
		}
		else
		{
			// D3DCULL_CW removes back faces for the game's models, D3DCULL_CCW when mirrored.
			const DWORD cullBack = ModelMirrored ? D3DCULL_CCW : D3DCULL_CW;
			const DWORD cullFront = ModelMirrored ? D3DCULL_CW : D3DCULL_CCW;

			// Back faces first, so blended front faces land on top of them.
			device->SetRenderState(D3DRS_CULLMODE, cullFront);
			result = draw();

			device->SetRenderState(D3DRS_CULLMODE, cullBack);
			device->SetVertexShader(it->second);
			const HRESULT frontResult = draw();
			if (FAILED(frontResult))
				result = frontResult;

			device->SetRenderState(D3DRS_CULLMODE, D3DCULL_NONE);
		}

		if (fixed)
			device->SetIndices(indices);
		if (indices)
			indices->Release();
		device->SetVertexShader(shader);
		shader->Release();
		return result;
	}

public:
	std::string_view description() override
	{
		return "FixIncorrectShading";
	}

	void declare_settings() override
	{
		Settings::FixIncorrectShading.watch([] { ApplyCheap(); });
	}

	bool apply() override
	{
		ApplyCheap();

		// Front copies are only made while the setting is Full, so switching to Full
		// shows on models loaded afterwards; switching away shows immediately.
		CreateVertexShader_hook = safetyhook::create_mid(Module::exe_ptr(CreateVertexShader_Return_Addr), CreateVertexShader_dest);
		StoreIndexBuffer_hook = safetyhook::create_mid(Module::exe_ptr(StoreIndexBuffer_Addr), StoreIndexBuffer_dest);
		SetMaterialStructure_hook = safetyhook::create_mid(Module::exe_ptr(SetMaterialStructure_Addr), SetMaterialStructure_dest);
		if (!CreateVertexShader_hook || !StoreIndexBuffer_hook || !SetMaterialStructure_hook)
			return false;

		for (int addr : DrawIndexedPrimitive_CallAddrs)
		{
			// call dword ptr [reg+148h], six bytes: a direct call plus a nop
			Memory::VP::InjectHook(Module::exe_ptr(addr), DrawIndexedPrimitive_dest, Memory::HookType::Call);
			Memory::VP::Nop(Module::exe_ptr(addr + 5), 1);
		}

		return true;
	}

	static FixIncorrectShading instance;
};
FixIncorrectShading FixIncorrectShading::instance;

class FixBinkLargeMovies : public Hook
{
	// Most cards don't support creating textures that aren't exact powers of 2, so game tries to find closest pow2 that would fit the movie
	// Sadly the function they use only goes up to 1024 max, anything larger will just use 1024 and cause a crash later
	// We'll just replace their AlignToPow2 func so we can work it out ourselves

	inline static SafetyHookMid Sumo_BinkGetPow2 = {};
	static void destination(SafetyHookContext& ctx)
	{
		int n = ctx.eax;
		// Handle the case where n is already a power of 2
		if (n && !(n & (n - 1))) {
			return;
		}

		// Set all bits after the most significant bit
		n--;
		n |= n >> 1;
		n |= n >> 2;
		n |= n >> 4;
		n |= n >> 8;
		n |= n >> 16;

		// Increment n to get the next power of 2
		n++;

		ctx.eax = n;
	}

public:
	std::string_view description() override
	{
		return "FixBinkLargeMovies";
	}

	bool validate() override
	{
		return true;
	}

	bool apply() override
	{
		constexpr int Sumo_BinkGetPow2_Addr = 0x14730;

		// patch start of func to 5 nops + ret
		Memory::VP::Patch(Module::exe_ptr(Sumo_BinkGetPow2_Addr), { 0x90, 0x90, 0x90, 0x90, 0x90, 0xC3 });

		// midhook func
		Sumo_BinkGetPow2 = safetyhook::create_mid(Module::exe_ptr(Sumo_BinkGetPow2_Addr), destination);
		return !!Sumo_BinkGetPow2;
	}

	static FixBinkLargeMovies instance;
};
FixBinkLargeMovies FixBinkLargeMovies::instance;

class FixPegasusClopping : public Hook
{
	const static int SndOff_PEGA_Addr = 0x4BCC0;

	inline static SafetyHookInline SndOff_PEGA = {};
	static void destination()
	{
		SndOff_PEGA.call();

		constexpr int SfxClop = 0x8D;
		Game::PrjSndRequest(SND_STOP | SfxClop);
	}

public:
	std::string_view description() override
	{
		return "FixPegasusClopping";
	}

	bool validate() override
	{
		return Settings::FixPegasusClopping;
	}

	void declare_settings() override
	{
		Settings::FixPegasusClopping.needs_restart();
	}

	bool apply() override
	{
		SndOff_PEGA = safetyhook::create_inline(Module::exe_ptr(SndOff_PEGA_Addr), destination);
		return !!SndOff_PEGA;
	}

	static FixPegasusClopping instance;
};
FixPegasusClopping FixPegasusClopping::instance;

class FixC2CRankings : public Hook
{
	// A lot of the C2C ranking code has a strange check that tries to OpenEventA an existing named event based on current process ID
	// However no code is included in the game to actually create this event first, so the OpenEventA call fails, and game skips the ranking code body
	// 
	// The only hit for that 0x19EA3FD3 magic number on google is a semi-decompiled Razor1911 crack, which contains code that creates this event
	// (searching github shows this might be "SecuROM_Tripwire")
	// 
	// Guess it's probably something that gets setup by the SecuROM stub code, and then game devs can add some kind of "if(SECUROM_CHECK) { do stuff }" which inserts the OpenEventA stuff
	// For the Steam release it seems they repacked the original pre-securom-wrapper 2006 game EXE without any changes, guess they forgot these checks were included?
public:
	std::string_view description() override
	{
		return "FixC2CRankings";
	}

	bool validate() override
	{
		return Settings::FixC2CRankings;
	}

	void declare_settings() override
	{
		Settings::FixC2CRankings.needs_restart();
	}

	bool apply() override
	{
		char Buffer[52];

		DWORD CurrentProcessId = GetProcessId(GetCurrentProcess());
		sprintf(Buffer, "v7_%04d", CurrentProcessId ^ 0x19EA3FD3);
		CreateEventA(0, 1, 1, Buffer);

		return true;
	}

	static FixC2CRankings instance;
};
FixC2CRankings FixC2CRankings::instance;

class PreventDESTSaveCorruption : public Hook
{
	// Games input remapping code loops over every dinput device detected
	// for each one it updates some 0xB0 block of device-data from 0x7C211C onward
	// however, player save data begins at 0x7C23E0, which leaves only 0x2C4 bytes for device-data
	// 0x2C4 / 0xB0 = ~4 blocks of device-data, but as mentioned it'll still loop over every device
	// So past 4 dinput devices it'll trample over anything after the 0x2C4 bytes :(
	const static int SumoInputDeviceLoop_Addr = 0xD85C0;

	// workaround it by lying to the function when it checks how many dinput devices are available
	// probably means you won't be able to remap devices past device #4, ah well
	inline static SafetyHookMid dest_hook = {};
	static void destination(safetyhook::Context& ctx)
	{
		if (ctx.eax > 4)
			ctx.eax = 4;
	}

public:
	std::string_view description() override
	{
		return "PreventDESTSaveCorruption";
	}

	bool validate() override
	{
		return Settings::PreventDESTSaveCorruption;
	}

	void declare_settings() override
	{
		Settings::PreventDESTSaveCorruption.needs_restart();
	}

	bool apply() override
	{
		dest_hook = safetyhook::create_mid(Module::exe_ptr(SumoInputDeviceLoop_Addr), destination);
		return !!dest_hook;
	}

	static PreventDESTSaveCorruption instance;
};
PreventDESTSaveCorruption PreventDESTSaveCorruption::instance;

class FixLensFlarePath : public Hook
{
	// Game tries to load in lens flare data from common/, but the game files have it inside media/, causing lens flare not to be drawn.
	// We'll just patch code to load from media/ instead
	// (only patch it if file actually exists inside media/ though, some may have already moved it to common/)

	const static int LoadLensFlareOffset_StringAddr = 0x1A29F8;

public:
	std::string_view description() override
	{
		return "FixLensFlarePath";
	}

	bool validate() override
	{
		return Settings::FixLensFlarePath;
	}

	void declare_settings() override
	{
		Settings::FixLensFlarePath.needs_restart();
	}

	bool apply() override
	{
		std::string NewPath = "\\media\\lens_flare_offset.bin";
		if (std::filesystem::exists("." + NewPath))
		{
			auto* patch_addr = Module::exe_ptr<char>(LoadLensFlareOffset_StringAddr);

			DWORD dwProtect;
			VirtualProtect((void*)patch_addr, NewPath.length(), PAGE_EXECUTE_READWRITE, &dwProtect);
			strcpy(patch_addr, NewPath.c_str());
			VirtualProtect((void*)patch_addr, NewPath.length(), dwProtect, &dwProtect);
		}

		return true;
	}

	static FixLensFlarePath instance;
};
FixLensFlarePath FixLensFlarePath::instance;

class FixFullPedalChecks : public Hook
{
	// Game has a few checks to see if pedal is at full-press, with a value of 255
	// For some reason the dinput controller code only returns a max value of ~253 though
	// This breaks things like the backfire effect which is only allowed when pedal is fully pressed
	// 
	// Game does seem to have some other checks which just look if pedal is above 250
	// so we'll apply that logic here and make any between 250-255 register as 255
	//
	// TODO: should we also apply for negative 250 as well?
	// TODO: not really sure what the channel numbers are for, maybe should only apply to channel 1...

	const static int GetVolume_Addr = 0x53720;
	const static int GetVolumeOld_Addr = 0x53750;

	inline static SafetyHookInline GetVolume = {};
	static int GetVolume_dest(int channel)
	{
		int result = GetVolume.call<int>(channel);
		if (!Settings::FixFullPedalChecks)
			return result;
		if (channel != 1 && channel != 2) // accelerate / brake pedals only
			return result;
		if (result < 255 && result >= 250)
			result = 255;
		return result;
	}

	inline static SafetyHookInline GetVolumeOld = {};
	static int GetVolumeOld_dest(int channel)
	{
		int result = GetVolumeOld.call<int>(channel);
		if (!Settings::FixFullPedalChecks)
			return result;
		if (channel != 1 && channel != 2) // accelerate / brake pedals only
			return result;
		if (result < 255 && result >= 250)
			result = 255;
		return result;
	}

public:
	std::string_view description() override
	{
		return "FixFullPedalChecks";
	}

	bool apply() override
	{
		GetVolume = safetyhook::create_inline(Module::exe_ptr(GetVolume_Addr), GetVolume_dest);
		GetVolumeOld = safetyhook::create_inline(Module::exe_ptr(GetVolumeOld_Addr), GetVolumeOld_dest);
		return !!GetVolume && !!GetVolumeOld;
	}

	static FixFullPedalChecks instance;
};
FixFullPedalChecks FixFullPedalChecks::instance;

class HideOnlineSigninText : public Hook
{
	// Online mode is no longer active, let's try to clean up the remnants of it

	inline static TogglePatch textPatch;
	inline static TogglePatch boxPatch;

	static void refresh()
	{
		textPatch.set(Settings::HideOnlineSigninText);
		boxPatch.set(Settings::HideOnlineSigninText);
	}

	inline static SafetyHookInline Sumo_DrawActionButtonName = {};
	static bool __fastcall Sumo_DrawActionButtonName_dest(uint8_t* thisptr, int unused, int buttonId)
	{
		int num = buttonId + (8 * *(DWORD*)(thisptr + 0x408));
		int buttonStringId = *(DWORD*)(thisptr + (4 * num) + 0x18);
		if (Settings::HideOnlineSigninText && buttonStringId == 664)
			return true;

		return Sumo_DrawActionButtonName.thiscall<bool>(thisptr, buttonId);
	}

	inline static SafetyHookInline Sumo_DrawActionButtonIcon1 = {};
	static bool __fastcall Sumo_DrawActionButtonIcon1_dest(uint8_t* thisptr, int unused, int buttonId)
	{
		int num = buttonId + (8 * *(DWORD*)(thisptr + 0x408));
		int buttonStringId = *(DWORD*)(thisptr + (4 * num) + 0x18);
		if (Settings::HideOnlineSigninText && buttonStringId == 664)
			return true;

		return Sumo_DrawActionButtonIcon1.thiscall<bool>(thisptr, buttonId);
	}

	inline static SafetyHookInline Sumo_DrawActionButtonIcon2 = {};
	static bool __fastcall Sumo_DrawActionButtonIcon2_dest(uint8_t* thisptr, int unused, int buttonId)
	{
		int num = buttonId + (8 * *(DWORD*)(thisptr + 0x408));
		int buttonStringId = *(DWORD*)(thisptr + (4 * num) + 0x18);
		if (Settings::HideOnlineSigninText && buttonStringId == 664)
			return true;

		return Sumo_DrawActionButtonIcon2.thiscall<bool>(thisptr, buttonId);
	}

public:
	std::string_view description() override
	{
		return "HideOnlineSigninText";
	}

	void declare_settings() override
	{
		Settings::HideOnlineSigninText.watch([] { refresh(); });
	}

	bool apply() override
	{
		constexpr int Sumo_PrintSignedInStatus_Addr = 0x41370;
		constexpr int Sumo_DrawSignedInStatusBox_PatchAddr = 0x43256;
		constexpr int Sumo_DrawActionButtonName_Addr = 0x46510;
		constexpr int Sumo_DrawActionButtonIcon1_Addr = 0x46A80;
		constexpr int Sumo_DrawActionButtonIcon2_Addr = 0x46B20;

		// Hide "Not Signed In" text
		textPatch.init(Module::exe_ptr(Sumo_PrintSignedInStatus_Addr), { 0xC3 });

		// Hide box that contains the message above
		boxPatch.init(Module::exe_ptr(Sumo_DrawSignedInStatusBox_PatchAddr), { 0xEB });

		refresh();

		// Don't allow "sign in" action button text/icon to show
		Sumo_DrawActionButtonName = safetyhook::create_inline(Module::exe_ptr(Sumo_DrawActionButtonName_Addr), Sumo_DrawActionButtonName_dest);
		Sumo_DrawActionButtonIcon1 = safetyhook::create_inline(Module::exe_ptr(Sumo_DrawActionButtonIcon1_Addr), Sumo_DrawActionButtonIcon1_dest);
		Sumo_DrawActionButtonIcon2 = safetyhook::create_inline(Module::exe_ptr(Sumo_DrawActionButtonIcon2_Addr), Sumo_DrawActionButtonIcon2_dest);

		return !!Sumo_DrawActionButtonName;
	}

	static HideOnlineSigninText instance;
};
HideOnlineSigninText HideOnlineSigninText::instance;

class FixFileLoadRace : public Hook
{
	static constexpr int ServiceRequest_Addr = 0x23670;      // Sumo_FileLoadServiceRequest
	static constexpr int ServiceRequestMoveDone_Addr = 0x2371A;
	static constexpr int sumo_fread_Addr = 0x23CF0;
	static constexpr int sumo_fread_finished_Addr = 0x23E30;

	// Request id meaning "nothing is in flight", answered without consulting
	// either list.
	static constexpr int NoRequest = 0x80000000;

	// The loader keeps its read requests on three doubly linked lists: free,
	// pending (queued, not started) and active (in progress). Each list header
	// holds its own guard semaphore at +0x8, and Sumo_ListPopFront and
	// Sumo_ListPushBack treat a null there as "no guard needed, mutate directly".
	//
	// Sumo_FileLoadServiceRequest takes both guard semaphores, nulls both header
	// fields, moves one request from pending to active, then puts the fields back
	// and releases. Nulling them is how it stops its own pop and push from
	// deadlocking on a semaphore it already holds, but the fields are global, so
	// for the length of that move every other thread reads "no guard needed" too:
	//
	//  - sumo_fread pushes onto the pending list with no lock, against the
	//    loader's concurrent pop, which can lose or duplicate a request.
	//  - sumo_fread_finished waits on a null handle. The wait fails, so it skips
	//    both list searches and answers "finished" for a read that has not
	//    started. LoadXmtsetObject then advances its state machine over object
	//    data that has not arrived.
	//
	// Holding a critical section across the move, and across the two functions
	// the main thread reaches those lists through, gives back the exclusion the
	// nulled fields drop. Nothing takes a guard semaphore before this lock, so
	// the two cannot deadlock against each other. The loader releases it before
	// the read itself, which suspends its own thread and would otherwise strand
	// anyone waiting.
	inline static CRITICAL_SECTION ListLock{};

	inline static SafetyHookMid ServiceRequest_hook = {};
	static void ServiceRequest_dest(SafetyHookContext& ctx)
	{
		EnterCriticalSection(&ListLock);
	}

	inline static SafetyHookMid ServiceRequestMoveDone_hook = {};
	static void ServiceRequestMoveDone_dest(SafetyHookContext& ctx)
	{
		LeaveCriticalSection(&ListLock);
	}

	inline static SafetyHookInline sumo_fread_hook = {};
	static uint32_t __cdecl sumo_fread_dest(void* buf, int numBytes, int a3, void* file, int* outSize)
	{
		EnterCriticalSection(&ListLock);
		uint32_t result = sumo_fread_hook.ccall<uint32_t>(buf, numBytes, a3, file, outSize);
		LeaveCriticalSection(&ListLock);

		// A read that queues nothing still hands back an id, and sumo_fread_finished
		// answers "finished" for it without consulting a list, so callers walk their
		// state machine over a buffer that was never filled. Reaching this with a
		// real read to make means the free list of request records ran dry.
		if (result == NoRequest && numBytes > 0 && file)
			spdlog::error("FixFileLoadRace: file loader refused a {} byte read, its data will be left unset", numBytes);

		return result;
	}

	inline static SafetyHookInline sumo_fread_finished_hook = {};
	static int __cdecl sumo_fread_finished_dest(int file, int requestId)
	{
		if (requestId == NoRequest)
			return sumo_fread_finished_hook.ccall<int>(file, requestId);

		EnterCriticalSection(&ListLock);
		int result = sumo_fread_finished_hook.ccall<int>(file, requestId);
		LeaveCriticalSection(&ListLock);

		return result;
	}

	static constexpr int LoadTextures_Addr = 0x2E8D1;
	static constexpr int XPR0Entry_Addr = 0x557BE0;    // g_Xmt_XPR0Entry
	static constexpr int TextureIndex_Addr = 0x55B22C;
	static constexpr int XPR0EntrySize = 20;

	// LoadTextures creates one texture per call from a 20 byte XPR0 entry,
	// walking g_Xmt_XPR0Entry through the xmtset's system memory block.
	// ReadXmtsetTexture builds that pointer out of the block's own contents, so
	// any read that lands late leaves it pointing outside the block and the first
	// field read faults. Finishing the xmtset short of textures is survivable,
	// reading unmapped memory is not.
	inline static SafetyHookMid LoadTextures_hook = {};
	static void LoadTextures_dest(SafetyHookContext& ctx)
	{
		uint8_t* xmt = reinterpret_cast<uint8_t*>(ctx.edi);
		uint8_t* head = *reinterpret_cast<uint8_t**>(xmt);                    // XMTSET::head
		uint8_t** objectHandle = *reinterpret_cast<uint8_t***>(xmt + 0x28);   // XMTSET::ObjectHandle
		const uint32_t blockSize = *reinterpret_cast<uint32_t*>(xmt + 0x3C);  // XMTSET::dwSysMemDataSize

		uint32_t& textureIdx = *reinterpret_cast<uint32_t*>(Module::exe_ptr(TextureIndex_Addr));

		// Same test LoadTextures makes a few instructions later, repeated here so
		// an xmtset already given up on doesn't report again on every call.
		if (!head || textureIdx >= *reinterpret_cast<uint32_t*>(head + 8))
			return;

		uint8_t* entry = *reinterpret_cast<uint8_t**>(Module::exe_ptr(XPR0Entry_Addr));
		uint8_t* block = objectHandle ? *objectHandle : nullptr;

		if (block && entry >= block && entry + XPR0EntrySize <= block + blockSize)
			return;

		spdlog::error("FixFileLoadRace: XPR0 entry {:p} outside xmtset block {:p}+{:X}, skipping its remaining textures",
			(void*)entry, (void*)block, blockSize);

		// Raising the index to the texture count makes that test read as done.
		textureIdx = *reinterpret_cast<uint32_t*>(head + 8);
	}

public:
	std::string_view description() override
	{
		return "FixFileLoadRace";
	}

	bool validate() override
	{
		return true;
	}

	bool apply() override
	{
		// Held only across a list pop and push, so a waiter is better off spinning
		// than paying for the trip into the kernel.
		InitializeCriticalSectionAndSpinCount(&ListLock, 4000);

		ServiceRequest_hook = safetyhook::create_mid(Module::exe_ptr(ServiceRequest_Addr), ServiceRequest_dest);
		ServiceRequestMoveDone_hook = safetyhook::create_mid(Module::exe_ptr(ServiceRequestMoveDone_Addr), ServiceRequestMoveDone_dest);
		sumo_fread_hook = safetyhook::create_inline(Module::exe_ptr(sumo_fread_Addr), sumo_fread_dest);
		sumo_fread_finished_hook = safetyhook::create_inline(Module::exe_ptr(sumo_fread_finished_Addr), sumo_fread_finished_dest);
		LoadTextures_hook = safetyhook::create_mid(Module::exe_ptr(LoadTextures_Addr), LoadTextures_dest);

		return ServiceRequest_hook && ServiceRequestMoveDone_hook && sumo_fread_hook && sumo_fread_finished_hook && LoadTextures_hook;
	}

	static FixFileLoadRace instance;
};
FixFileLoadRace FixFileLoadRace::instance;

// LoadXmtsetObject builds an xmtset's objects in one state and its textures in
// the next, each by calling a worker over and over until half a millisecond of
// the frame has gone.
// 
// The worker says when it has nothing left to do, but that only gets checked
// after the loop has exited, so a state that finishes early still wastes time
// in the loop.
//
// Each loop saves the time it started at and repeats while GetNowCpuTime() minus
// that stays under 0.5. Backdating the saved time makes the next comparison read
// as over budget, ending the loop on its own so it falls into the completion
// check it was always going to make.
class FileLoadSliceEndsEarly : public Hook
{
	// Both sites are "mov bl, al" straight after the worker returns, so al still
	// holds its answer and the following call is the only relative operand.
	static constexpr int ReadObjects_Addr = 0x2E399;
	static constexpr int LoadTextures_Addr = 0x2E3F5;

	// Where both loops keep the millisecond their slice began at.
	static constexpr int SliceStart_Offset = 0x1C;

	// Far enough back that the subtraction clears 0.5 by any margin a frame timer
	// could produce.
	static constexpr float Backdated = -1.0e9f;

	inline static SafetyHookMid ReadObjects_hook = {};
	inline static SafetyHookMid LoadTextures_hook = {};

	static void EndSliceWhenDone(SafetyHookContext& ctx)
	{
		if (ctx.eax & 0xFF)
			*reinterpret_cast<float*>(ctx.esp + SliceStart_Offset) = Backdated;
	}

public:
	std::string_view description() override
	{
		return "FileLoadSliceEndsEarly";
	}

	bool validate() override
	{
		return Settings::FramerateFastLoad > 0;
	}

	bool apply() override
	{
		ReadObjects_hook = safetyhook::create_mid(Module::exe_ptr(ReadObjects_Addr), EndSliceWhenDone);
		LoadTextures_hook = safetyhook::create_mid(Module::exe_ptr(LoadTextures_Addr), EndSliceWhenDone);

		return ReadObjects_hook && LoadTextures_hook;
	}

	static FileLoadSliceEndsEarly instance;
};
FileLoadSliceEndsEarly FileLoadSliceEndsEarly::instance;

// outrun2006.ini parser fix
// Games ini reader uses sub_4304B0 to parse DX/WINDOWED=X line, which copies the value to a 32-bit int pointer
// The ini code passes pointer to g_Cfg_DxWindowed though, which is an 8-bit byte, not 32-bit.
// After that byte comes the setting for enabling glow, and two bytes related to mipmapping
// So if an INI is present with DX/WINDOWED line it'll always clear those following bytes
// Not a huge deal in vanilla game, but this now stops our RestoreSkyGlow fix from working..
class FixOutRunIniRead : public Hook
{
	static void __cdecl destination(uint8_t* dest)
	{
		typedef void (*sub_4304B0_fn)(int*);
		sub_4304B0_fn sub_4304B0 = Module::fn_ptr<sub_4304B0_fn>(0x304B0);
		int temp = 0;
		sub_4304B0(&temp);
		*dest = temp;
	}

public:
	std::string_view description() override
	{
		return "FixOutRunIniRead";
	}

	bool validate() override
	{
		return true;
	}

	bool apply() override
	{
		Memory::VP::InjectHook(Module::exe_ptr(0xE704), destination, Memory::HookType::Call);

		return true;
	}

	static FixOutRunIniRead instance;
};
FixOutRunIniRead FixOutRunIniRead::instance;

// Sumo UI wraparound fix
// For some reason UIs with options layed out vertically (pause menu) allow wraparound
// from top/bottom ends, but the UIs that are horizontal (main menu) don't.
// 
// Added hooks to allow these horizontal menus to wrap-around too, makes it a
// little quicker to get to the ends of the lists now.
class MenuSelectionWrap : public Hook
{
	static constexpr int Increment_Addr = 0x11BB10;
	static constexpr int Decrement_Addr = 0x11BBA0;

	static constexpr int MaxIndex_Offset = 0xAC;
	static constexpr int PrevIndex_Offset = 0xB0;
	static constexpr int CurIndex_Offset = 0xB4;

	// Some menus have their own selected-index tests which skip calling Increment/Decrement
	// if the tests fail, not really sure why since Inc/Dec also tested index too.
	// Just nop these out so they call into our hooks.
	struct Guard { int addr; int size; };
	static constexpr Guard Guards[] = {
		{ 0xD35BF, 6 }, // stage select, left (right side guard checks for higher value than list actually contains, dev mistake?)
		{ 0xCBDB6, 6 }, // game mode select, left
		{ 0xCBE66, 6 }, // game mode select, right
		{ 0xCF51B, 6 }, // sub_4CEF30, left
		{ 0xCF5E8, 6 }, // sub_4CEF30, right
		{ 0xD91E8, 2 }, // sub_4D90A0, left
		{ 0xD91FE, 2 }, // sub_4D90A0, right
	};

	static int& field(void* thisptr, int offset)
	{
		return *reinterpret_cast<int*>(reinterpret_cast<uint8_t*>(thisptr) + offset);
	}

	// Neither function's index arithmetic can land on an odd entry, so the resting
	// one for the target is handed over as entry 0, where an index of -1 sends the
	// increment half. init_465860 copies the three dwords out during the call, so
	// the stand-in only has to outlive that.
	static int wrapTo(void* thisptr, int target)
	{
		uint32_t** table = reinterpret_cast<uint32_t**>(thisptr);
		uint32_t* entries = *table;

		const int resting = 3 * (2 * target + 1);
		uint32_t wrapEntry[3] = { entries[resting], entries[resting + 1], entries[resting + 2] };

		*table = wrapEntry;
		field(thisptr, CurIndex_Offset) = -1;
		int result = Increment_hook.thiscall<int>(thisptr);
		*table = entries;

		const int landedOn = field(thisptr, CurIndex_Offset);

		field(thisptr, CurIndex_Offset) = target;
		field(thisptr, PrevIndex_Offset) = target;

		return result;
	}

	inline static SafetyHookInline Increment_hook = {};
	static int __fastcall Increment_dest(void* thisptr, int unused)
	{
		int& current = field(thisptr, CurIndex_Offset);
		const int maxIndex = field(thisptr, MaxIndex_Offset);

		if (current < maxIndex)
			return Increment_hook.thiscall<int>(thisptr);

		return wrapTo(thisptr, 0);
	}

	inline static SafetyHookInline Decrement_hook = {};
	static int __fastcall Decrement_dest(void* thisptr, int unused)
	{
		int& current = field(thisptr, CurIndex_Offset);
		const int maxIndex = field(thisptr, MaxIndex_Offset);

		// A single option has nowhere to wrap to.
		if (current > 0 || maxIndex <= 0)
			return Decrement_hook.thiscall<int>(thisptr);

		return wrapTo(thisptr, maxIndex);
	}

public:
	std::string_view description() override
	{
		return "MenuSelectionWrap";
	}

	bool validate() override
	{
		return true;
	}

	bool apply() override
	{
		Increment_hook = safetyhook::create_inline(Module::exe_ptr(Increment_Addr), Increment_dest);
		Decrement_hook = safetyhook::create_inline(Module::exe_ptr(Decrement_Addr), Decrement_dest);

		for (const Guard& guard : Guards)
			Memory::VP::Nop(Module::exe_ptr<uint8_t>(guard.addr), guard.size);

		return !!Increment_hook && !!Decrement_hook;
	}

	static MenuSelectionWrap instance;
};
MenuSelectionWrap MenuSelectionWrap::instance;

// Two bugs in how the PC port builds its lit material shaders.
//
// (1) Vertex shaders are joined from fragments in VsUnit_Lighting. The specular fragment at 0x61FC88 works out its
// diffuse with -r10 (dp3 r5.x, -r10, c37) but its specular with +r10 (dp3 r5.y, r10, r3), so lit() put the
// highlight on the side facing away from the light. The game's own point-light fragment uses -r10 for both, and
// so does the arcade OutRun 2 SP program. The inverted-normal fragment at 0x61FDC8 (materials with flag w & 4)
// holds the same dp3 but uses +r10 for both terms, so it is already right and stays as it is. One token fixes it.
//
// (2) The pixel shader builder (0x40B200) emulates the Xbox register combiners. It skips every combiner stage
// that writes V1 (the specular register, which ps_1_1 cannot write to: second key & 0xF0 == 0x50), but still
// ends with the Xbox final combiner's default R0 + V1, so the specular is added unmasked. The stages it drops are
// the masks: (0x09050000, 0x50) V1 = T1 * V1 (the F50 grille: glints on the wires only) and (0x05080000, 0x50),
// (0x05380000, 0x20050) V1 = V1 * T0, then V1 = 4 * V1 * (1 - T0.a) (reflective car paint; paint textures are DXT1
// with alpha 1, so on the arcade the paint gets no vertex highlight and its shine is the cube reflection). Without
// them the fixed highlight washed the car tops white. The fix reads the combiner keys the builder emitted and,
// when such stages are present, replays them into a spare register just before the final combiner, which then
// adds that register instead of V1. Works for the ps_1_1 builder and the ps_1_4 one (AMD, or cards whose top
// pixel shader version is 1.4), and whatever the other shader settings changed.
class FixSpecularSign : public Hook
{
	inline static SafetyHookMid psHook = {};

	// dp3 r5.y, r10, r3 in the specular fragment; the source token below is the r10 one
	static constexpr int SpecularNormalToken_Addr = 0x21FD18;
	static constexpr uint32_t SpecularNormalToken_Orig = 0x80E4000A; // r10
	static constexpr uint32_t SpecularNormalToken_Fixed = 0x81E4000A; // -r10

	static constexpr int CreatePixelShader_Addr = 0xB431;

	// ConstructPixelShaderProgram's output: colour op keys, their second words, entry count in the low nibble
	static constexpr int PsdColorOp_Addr = 0x49BCC0;
	static constexpr int PsdColorOp2_Addr = 0x49BCF0;
	static constexpr int PsdCount_Addr = 0x49BD14;
	static constexpr uint32_t MaxCombinerEntries = 9;

	// Xbox register -> PC register token, per builder
	struct Regs
	{
		uint32_t version;
		uint32_t t0, t0_comp_a, t1; // Xbox T0, 1 - T0.a, T1 as sources
		uint32_t scratch_dst, scratch_src; // Xbox R1 (free once the stages are done)
		uint32_t finalR0; // source token of R0 in the final combiner's add
	};
	static constexpr Regs Ps11 = { 0xFFFF0101, 0xB0E40000, 0xB6FF0000, 0xB0E40001, 0x80070001, 0x80E40001, 0x80E40000 };
	static constexpr Regs Ps14 = { 0xFFFF0104, 0x80E40000, 0x86FF0000, 0x80E40001, 0x80070005, 0x80E40005, 0x80E40004 };
	static constexpr uint32_t V1 = 0x90E40001;
	static constexpr uint32_t X4Sat = 0x02100000; // destination shift x4 + saturate

	static constexpr size_t MaxTokens = 512;
	inline static uint32_t fixedTokens[MaxTokens];
	inline static int fixedCount = 0, failedCount = 0;

	static void before_create_ps(safetyhook::Context& ctx)
	{
		if (!Settings::FixSpecularSign)
			return;
		auto** arg = reinterpret_cast<const uint32_t**>(ctx.esp + 4); // CreatePixelShader(device, tokens, out)
		const uint32_t* t = *arg;
		if (!t)
			return;
		const Regs* r = t[0] == Ps11.version ? &Ps11 : t[0] == Ps14.version ? &Ps14 : nullptr;
		if (!r)
			return;

		// Replay the dropped V1 stages, in order, as instructions on the scratch register
		uint32_t extra[32];
		size_t n = 0;
		uint32_t cur = V1;
		const uint32_t count = *Module::exe_ptr<uint32_t>(PsdCount_Addr) & 0xF;
		const uint32_t* op = Module::exe_ptr<uint32_t>(PsdColorOp_Addr);
		const uint32_t* op2 = Module::exe_ptr<uint32_t>(PsdColorOp2_Addr);
		for (uint32_t i = 0; i < count && i < MaxCombinerEntries; i++)
		{
			if ((op2[i] & 0xF0) != 0x50)
				continue;
			if (op[i] == 0 && op2[i] == 0x50)
				continue; // empty stage
			if (n + 4 > std::size(extra))
				return;
			if (op[i] == 0x09050000 && op2[i] == 0x50) // V1 = T1 * V1
			{
				extra[n++] = 0x00000005; extra[n++] = r->scratch_dst; extra[n++] = r->t1; extra[n++] = cur;
			}
			else if (op[i] == 0x05080000 && op2[i] == 0x50) // V1 = V1 * T0
			{
				extra[n++] = 0x00000005; extra[n++] = r->scratch_dst; extra[n++] = cur; extra[n++] = r->t0;
			}
			else if (op[i] == 0x05380000 && op2[i] == 0x20050) // V1 = 4 * V1 * (1 - T0.a)
			{
				extra[n++] = 0x00000005; extra[n++] = r->scratch_dst | X4Sat; extra[n++] = cur; extra[n++] = r->t0_comp_a;
			}
			else
				return; // a V1 stage we don't know: leave the shader as the game built it
			cur = r->scratch_src;
		}
		if (n == 0)
			return;

		// Find the final combiner's add rD.xyz, R0, v1 (the last instruction before the closing co-issued mov)
		size_t len = 0;
		while (len < MaxTokens && t[len] != 0x0000FFFF)
			len++;
		if (len + 1 + n > MaxTokens)
			return;
		size_t add = 0;
		for (size_t i = len; i-- > 1;)
		{
			if (i + 3 < len && t[i] == 0x00000002 && t[i + 1] == 0x80070000 && t[i + 2] == r->finalR0 && t[i + 3] == V1)
			{
				add = i;
				break;
			}
		}
		if (!add)
			return;

		memcpy(fixedTokens, t, add * 4);
		memcpy(fixedTokens + add, extra, n * 4);
		memcpy(fixedTokens + add + n, t + add, (len + 1 - add) * 4);
		fixedTokens[add + n + 3] = cur;

		// Check the device takes it (ps_1_x has 8 arithmetic slots) before handing it to the game
		IDirect3DDevice9* device = reinterpret_cast<IDirect3DDevice9*>(ctx.eax);
		IDirect3DPixelShader9* test = nullptr;
		if (!device || FAILED(device->CreatePixelShader(reinterpret_cast<const DWORD*>(fixedTokens), &test)))
		{
			if (failedCount++ < 3)
				spdlog::warn("FixSpecularSign: masked pixel shader rejected by the device, keeping the game's");
			return;
		}
		test->Release();
		*arg = fixedTokens;
		if (fixedCount++ < 8)
			spdlog::info("FixSpecularSign: ps_1_{} pixel shader masks its specular like the arcade ({} stage(s))",
				r == &Ps11 ? 1 : 4, n / 4);
	}

public:
	std::string_view description() override
	{
		return "FixSpecularSign";
	}

	bool validate() override
	{
		return Settings::FixSpecularSign;
	}

	void declare_settings() override
	{
		// the shaders are built and created once, when the game starts
		Settings::FixSpecularSign.needs_restart();
	}

	bool apply() override
	{
		uint32_t* token = Module::exe_ptr<uint32_t>(SpecularNormalToken_Addr);
		if (*token != SpecularNormalToken_Orig)
		{
			spdlog::error("FixSpecularSign: unexpected vertex shader token {:08x}, not patching", *token);
			return false;
		}
		Memory::VP::Patch<uint32_t>(token, SpecularNormalToken_Fixed);
		psHook = safetyhook::create_mid(Module::exe_ptr(CreatePixelShader_Addr), before_create_ps);
		return !!psHook;
	}
	static FixSpecularSign instance;
};
FixSpecularSign FixSpecularSign::instance;

class FixRevLightGlow : public Hook
{
	// The HUD draws the lit REV light (sprite 0x30002) through 0x42D5F0; its last argument is the sprite flags,
	// pushed as an immediate. The low byte picks the blend: bits 0-3 DESTBLEND, bits 4-7 SRCBLEND (D3DBLEND - 1),
	// 0 = the default (SRCALPHA / INVSRCALPHA). The Xbox draws this sprite additively: SRCALPHA / ONE = 0x41.
	// The sprite's bright core sits right of its centre (a darker rim fills the left); the solid draw hid that, but
	// drawn additively the core lands ~4 HUD units right of the lamp socket, so we also move it 4 units left.
	static constexpr int RevLight_Call_Addr = 0xB90E1; // push 0x8000; push -1; push 5.0f; push 0x12 (y); push 0x28 (x)
	static constexpr uint8_t Call_Orig[] = { 0x68, 0x00, 0x80, 0x00, 0x00, 0x6A, 0xFF, 0x68, 0x00, 0x00, 0xA0, 0x40, 0x6A, 0x12, 0x6A, 0x28 };
	static constexpr int Flags_Offset = 1;
	static constexpr int X_Offset = 15;
	static constexpr uint32_t Flags_Additive = 0x8041;
	static constexpr uint8_t X_Centred = 0x28 - 4;

public:
	std::string_view description() override
	{
		return "FixRevLightGlow";
	}

	bool validate() override
	{
		return Settings::FixRevLightGlow;
	}

	void declare_settings() override
	{
		Settings::FixRevLightGlow.needs_restart();
	}

	bool apply() override
	{
		uint8_t* code = Module::exe_ptr<uint8_t>(RevLight_Call_Addr);
		if (memcmp(code, Call_Orig, sizeof(Call_Orig)) != 0)
		{
			spdlog::error("FixRevLightGlow: unexpected code at the REV light draw, not patching");
			return false;
		}
		Memory::VP::Patch<uint32_t>(code + Flags_Offset, Flags_Additive);
		Memory::VP::Patch<uint8_t>(code + X_Offset, X_Centred);
		return true;
	}

	static FixRevLightGlow instance;
};
FixRevLightGlow FixRevLightGlow::instance;

// While a car's lights are on, its headlight beam is drawn part way through a run of model draws, and that draw
// changes stage 0's texture, sampler and texture stage states and empties stages 1 to 3 straight on the device.
// SetMaterialStructure and ChangeTexAttribute only set a state when it differs from what they last set, so the
// next model whose material matches the last one is drawn with the beam's leftovers: on the driver, wrong hands
// and head. Putting back what the beam changed on the stages materials use keeps the device in step with those
// records. Stage 3 holds the scene effect texture, which materials never set, and is left as the beam leaves it.
class FixHeadlightBeamState : public Hook
{
	static constexpr int DrawHeadlightBeam_Addr = 0x16AA0;
	static constexpr int NumMaterialStages = 3;

	static constexpr D3DSAMPLERSTATETYPE BeamSamplerStates[] = {
		D3DSAMP_ADDRESSU, D3DSAMP_ADDRESSV, D3DSAMP_MINFILTER, D3DSAMP_MAGFILTER, D3DSAMP_MIPFILTER
	};
	static constexpr D3DTEXTURESTAGESTATETYPE BeamStageStates[] = {
		D3DTSS_COLORARG1, D3DTSS_COLORARG2, D3DTSS_COLOROP, D3DTSS_ALPHAARG1, D3DTSS_ALPHAARG2, D3DTSS_ALPHAOP
	};

	inline static SafetyHookInline DrawHeadlightBeam_hook = {};
	static int __cdecl DrawHeadlightBeam_dest()
	{
		IDirect3DDevice9* device = Game::D3DDevice();

		IDirect3DBaseTexture9* textures[NumMaterialStages] = {};
		DWORD samplerStates[std::size(BeamSamplerStates)] = {};
		DWORD stageStates[std::size(BeamStageStates)] = {};
		for (int i = 0; i < NumMaterialStages; i++)
			device->GetTexture(i, &textures[i]);
		for (size_t i = 0; i < std::size(BeamSamplerStates); i++)
			device->GetSamplerState(0, BeamSamplerStates[i], &samplerStates[i]);
		for (size_t i = 0; i < std::size(BeamStageStates); i++)
			device->GetTextureStageState(0, BeamStageStates[i], &stageStates[i]);

		const int result = DrawHeadlightBeam_hook.ccall<int>();

		for (int i = 0; i < NumMaterialStages; i++)
		{
			device->SetTexture(i, textures[i]);
			if (textures[i])
				textures[i]->Release();
		}
		for (size_t i = 0; i < std::size(BeamSamplerStates); i++)
			device->SetSamplerState(0, BeamSamplerStates[i], samplerStates[i]);
		for (size_t i = 0; i < std::size(BeamStageStates); i++)
			device->SetTextureStageState(0, BeamStageStates[i], stageStates[i]);

		return result;
	}

public:
	std::string_view description() override
	{
		return "FixHeadlightBeamState";
	}

	bool validate() override
	{
		return true;
	}

	bool apply() override
	{
		DrawHeadlightBeam_hook = safetyhook::create_inline(Module::exe_ptr(DrawHeadlightBeam_Addr), DrawHeadlightBeam_dest);
		return !!DrawHeadlightBeam_hook;
	}

	static FixHeadlightBeamState instance;
};
FixHeadlightBeamState FixHeadlightBeamState::instance;
