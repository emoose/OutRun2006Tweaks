#include "pch.hpp"

#include "interpolation.hpp"

namespace Settings
{
	Setting<float> FramerateInterpolationDebugAlpha{ "Performance", "FramerateInterpolationDebugAlpha", -1.0f,
		"Pins the interpolation alpha to a fixed value instead of working it out from frame timing. Negative uses the real one." };
	Setting<bool> FramerateInterpolationDebugLog{ "Performance", "FramerateInterpolationDebugLog", false,
		"Logs the first few interpolated values of each run." };
}

//
// Frame interpolation: draws cars, camera and effects at positions between two
// game ticks, so the picture stays smooth above the fixed 60Hz update rate.
//
// The game already contains the parts needed for this, unused. Every car *_Ctrl
// function copies its transform into a "previous" slot each tick, and the
// display matrix builders lerp between that and the current one using an alpha
// from sub_4493E0, which reads g_InterpAlpha.
// 
// Nothing in the game ever writes g_InterpAlpha however, so the alpha is always 
// 1.0 and the lerp always lands on the current transform. 
// Writing a fractional alpha and running the display builders again each rendered 
// frame lets us make use of the existing interpolation.
//
// Though that alone is not enough, as the engine also computes derived transforms
// during the tick and stores them for the draw to reuse: character matrices,
// camera prev-state, Oso objects, HAM hearts and lines, stage scale.
// 
// Most of those are built from car matrices, so they are wrong as soon as a car is
// drawn somewhere other than its tick position, and each needs its own previous/current pair.
// Some of them are read back by tick code as well as by drawing code, so they are put back 
// before the next tick runs.
//
namespace Interp
{

static float LerpF(float a, float b, float t) { return a + (b - a) * t; }

// cam_ang_128 is euler radians; take the shortest arc so a wrap through
// +/-pi doesn't spin the view the long way round for one frame.
static float LerpAngle(float a, float b, float t)
{
	constexpr float kPi = 3.14159265358979f;
	float d = b - a;
	while (d > kPi) d -= kPi * 2.0f;
	while (d < -kPi) d += kPi * 2.0f;
	return a + d * t;
}

static void LerpVec(D3DVECTOR& out, const D3DVECTOR& a, const D3DVECTOR& b, float t)
{
	out.x = LerpF(a.x, b.x, t);
	out.y = LerpF(a.y, b.y, t);
	out.z = LerpF(a.z, b.z, t);
}

// Cars observed during the most recent game tick. The game re-registers
// every live car each tick, so this list is rebuilt from scratch then.
// On 0-tick frames we deliberately keep the previous contents and replay
// against them - those pointers stay valid because car alloc/free only
// happens inside ModeControl/EventControl, which only run when a tick runs.
static std::vector<EVWORK_CAR*> InterpCars;
static bool InterpCollecting = false;

// Advanced at the top of each tick. Lets per-object state tell which tick it
// was last refreshed in.
static uint32_t InterpTickCounter = 0;

// A car or camera that moves further than this in one tick has been placed
// somewhere new rather than driven there (race start, camera cut, traffic
// recycled ahead of the player), so it is drawn at its tick position instead
// of part way along the jump.
static constexpr float TeleportDistance = 10.0f;

// In-car characters whose base matrix was baked from the car this tick.
struct CharEntry { EVWORK_CAR* car; void* rob; int index; };
static std::vector<CharEntry> InterpChars;

// --- Oso objects (beach balls, cones, UFOs, coins, rings...) ---
//
// OsoDynamics_Disp already interpolates: it lerps position between
// d3dmatrix_0 (current) and d3dmatrixE0 (prev), and rotation via
// SolveMatrixYXZ + sub_40F480, all off sub_4493E0's alpha. But it finishes
// with
//
//     qmemcpy(&a1->d3dmatrixE0, a1, sizeof(a1->d3dmatrixE0));   // prev = cur
//
// INSIDE the Disp - so the prev-state advances once per rendered frame
// instead of once per tick. The frame after a tick sees prev == cur and
// draws uninterpolated, so the object alternates and reads as 60Hz. Same
// self-consuming prev-state shape as the camera's sub_482F20.
//
// Fix: keep our own per-object prev, captured at OsoDynamics_Ctrl entry
// (where d3dmatrix_0 still holds the previous tick's final state), and
// write it into d3dmatrixE0 before each Disp. The function's own writeback
// then doesn't matter, because we overwrite it again next frame.
static constexpr int OsoDynMaxTracked = 64;

struct OsoDynEntry
{
	EvWorkOsoDynamics* obj;
	uint32_t lastCtrl;  // tick OsoDynamics_Ctrl last ran for this object
	D3DMATRIX prev;
};
static OsoDynEntry OsoDynPrev[OsoDynMaxTracked]{};
static int OsoDynPrevCount = 0;

static OsoDynEntry* OsoDynFind(EvWorkOsoDynamics* obj)
{
	for (int i = 0; i < OsoDynPrevCount; i++)
	{
		if (OsoDynPrev[i].obj == obj)
			return &OsoDynPrev[i];
	}
	return nullptr;
}

static SafetyHookMid OsoDynCtrl_hook = {};
static void OsoDynCtrl_dest(SafetyHookContext& ctx)
{
	if (!Settings::FramerateInterpolation)
		return;

	auto* obj = reinterpret_cast<EvWorkOsoDynamics**>(ctx.esp)[1]; // [esp]=retaddr
	if (!obj)
		return;

	OsoDynEntry* e = OsoDynFind(obj);
	if (!e)
	{
		if (OsoDynPrevCount < OsoDynMaxTracked)
		{
			e = &OsoDynPrev[OsoDynPrevCount++];
		}
		else
		{
			// Entries are never retired when an object goes away, so take over the
			// one whose Ctrl has gone longest without running. All of them running
			// this tick means the table is genuinely full.
			e = &OsoDynPrev[0];
			for (int i = 1; i < OsoDynPrevCount; i++)
				if (uint32_t(InterpTickCounter - OsoDynPrev[i].lastCtrl) >
					uint32_t(InterpTickCounter - e->lastCtrl))
					e = &OsoDynPrev[i];

			if (e->lastCtrl == InterpTickCounter)
				return;
		}
		e->obj = obj;
	}

	// d3dmatrix_0 still holds last tick's final state at this point.
	e->prev = obj->d3dmatrix_0;
	e->lastCtrl = InterpTickCounter;
}

static SafetyHookMid OsoDynDisp_hook = {};
static void OsoDynDisp_dest(SafetyHookContext& ctx)
{
	if (!Settings::FramerateInterpolation)
		return;

	auto* obj = reinterpret_cast<EvWorkOsoDynamics**>(ctx.esp)[1];
	if (!obj)
		return;

	if (OsoDynEntry* e = OsoDynFind(obj))
		obj->d3dmatrixE0 = e->prev;
}

// OsoCommonFunc_Disp has no interpolation at all - it draws straight from
// the object's matrix at offset 0 via mxPushLoadMatrix, and there is no
// prev-state anywhere to lerp from. So we keep our own prev/cur per object
// and briefly substitute an interpolated matrix across the push:
//
//   4a8aae  push esi                 <- entry hook: write interpolated
//   4a8aaf  call mxPushLoadMatrix        (copies it onto the matrix stack)
//   4a8ab4  add  esp, 4              <- post hook: restore the real one
//
// Both sites are past the two early-return branches (which jump to
// 0x4A8B49), and esi holds the object at both. Because the struct is only
// modified across that one call, no tick code can ever observe an
// interpolated value - unlike field_D28, this cannot leak into gameplay.
static constexpr int OsoCommonMaxTracked = 128;
struct OsoCommonEntry
{
	OsoCommonWork* obj;
	uint32_t tick;      // tick the prev<-cur shift last ran for
	uint32_t lastSeen;  // tick we last observed this object being drawn
	float prev[16];
	float cur[16];
};
static OsoCommonEntry OsoCommonPrev[OsoCommonMaxTracked]{};
static int OsoCommonCount = 0;

static float OsoCommonSaved[16]{};
static OsoCommonWork* OsoCommonPending = nullptr;

static SafetyHookMid OsoCommonDisp_hook = {};
static void OsoCommonDisp_dest(SafetyHookContext& ctx)
{
	OsoCommonPending = nullptr;

	if (!Settings::FramerateInterpolation)
		return;

	auto* obj = reinterpret_cast<OsoCommonWork*>(ctx.esi);
	if (!obj)
		return;

	OsoCommonEntry* e = nullptr;
	for (int i = 0; i < OsoCommonCount; i++)
	{
		if (OsoCommonPrev[i].obj == obj)
		{
			e = &OsoCommonPrev[i];
			break;
		}
	}

	if (!e)
	{
		if (OsoCommonCount < OsoCommonMaxTracked)
		{
			e = &OsoCommonPrev[OsoCommonCount++];
		}
		else
		{
			// Entries are never explicitly retired, objects just stop being drawn
			// so recycle whichever slot has gone longest unseen rather than giving 
			// up on interpolating new objects entirely.
			e = &OsoCommonPrev[0];
			for (int i = 1; i < OsoCommonCount; i++)
				if (uint32_t(InterpTickCounter - OsoCommonPrev[i].lastSeen) >
					uint32_t(InterpTickCounter - e->lastSeen))
					e = &OsoCommonPrev[i];
		}

		e->obj = obj;
		e->lastSeen = InterpTickCounter;
		e->tick = InterpTickCounter;
		memcpy(e->cur, &obj->matrix_0, sizeof(e->cur));
		memcpy(e->prev, &obj->matrix_0, sizeof(e->prev));
	}

	// Our hook is past this Disp's early-return, so a hidden object stops
	// updating here entirely. After a few unseen ticks whatever is in prev/cur
	// is stale, and lerping from it would fling the object in from wherever it
	// was last drawn, so restart cleanly instead. A frame that runs two ticks
	// leaves a two-tick gap without the object ever being hidden, which has to
	// stay below this.
	constexpr uint32_t OsoCommonStaleTicks = 4;
	const bool stale = uint32_t(InterpTickCounter - e->lastSeen) > OsoCommonStaleTicks;
	e->lastSeen = InterpTickCounter;

	if (stale)
	{
		memcpy(e->cur, &obj->matrix_0, sizeof(e->cur));
		memcpy(e->prev, &obj->matrix_0, sizeof(e->prev));
		e->tick = InterpTickCounter;
	}
	// Shift prev<-cur once per tick, not once per rendered frame. Doing it
	// per frame is exactly what breaks OsoDynamics_Disp.
	else if (e->tick != InterpTickCounter)
	{
		memcpy(e->prev, e->cur, sizeof(e->prev));
		memcpy(e->cur, &obj->matrix_0, sizeof(e->cur));
		e->tick = InterpTickCounter;
	}

	const float a = Game::GetInterpAlpha();

	memcpy(OsoCommonSaved, &obj->matrix_0, sizeof(OsoCommonSaved));
	OsoCommonPending = obj;

	// Component-wise blend. Translation is exact; for the 3x3 this is an
	// approximation, but per-tick rotation deltas are small enough that the
	// orthonormality error is far below anything visible, and unlike
	// rebuilding from euler angles it preserves any scale baked into the
	// matrix (which this Disp does apply for some model ids).
	float* m = reinterpret_cast<float*>(&obj->matrix_0);
	for (int i = 0; i < 16; i++)
		m[i] = e->prev[i] + (e->cur[i] - e->prev[i]) * a;
}

static SafetyHookMid OsoCommonPost_hook = {};
static void OsoCommonPost_dest(SafetyHookContext&)
{
	if (!OsoCommonPending)
		return;

	memcpy(&OsoCommonPending->matrix_0, OsoCommonSaved, sizeof(OsoCommonSaved));
	OsoCommonPending = nullptr;
}

static SafetyHookMid CalcCharMatrix_hook = {};
static void CalcCharMatrix_dest(SafetyHookContext& ctx)
{
	if (!InterpCollecting)
		return;

	auto* car = reinterpret_cast<EVWORK_CAR*>(ctx.esi);
	auto* stack = reinterpret_cast<uint32_t*>(ctx.esp); // [0]=retaddr
	void* rob = reinterpret_cast<void*>(stack[1]);
	int index = static_cast<int>(stack[2]);

	if (!car || !rob)
		return;

	for (auto& e : InterpChars)
	{
		if (e.rob == rob)
		{
			e.car = car;
			e.index = index;
			return;
		}
	}

	InterpChars.push_back({ car, rob, index });
}

// --- Camera ---
//
// sub_482F20 (reached via CalcCameraMatrix) builds the view matrix by lerping
// from a prev-state kept inside the camera at +0x384..+0x3B4 to cam_pos_F8 /
// cam_ang_128, and overwrites that prev-state with the current values on the
// way out. The tick's own call has therefore always consumed it, and calling
// CalcCameraMatrix again per rendered frame would lerp the current values onto
// themselves, leaving the camera at its tick position while the cars move.
//
// So the camera's inputs (cam_pos_F8, look_pos_104, cam_ang_128) are recorded
// before each tick, lerped here, written in, and CalcCameraMatrix is called
// with alpha forced to 1.0 so its own lerp lands exactly on them.

static D3DVECTOR CameraPrevPos{};
static D3DVECTOR CameraPrevLook{};
static D3DVECTOR CameraPrevAng{};
static bool CameraPrevValid = false;

// Camera values of the last frame drawn while the game was running.
//
// The pause menu stops every event's Ctrl, cars and camera alike. The cars are
// replayed at the alpha the last frame used, while the camera's recorded prev
// collapses onto its current value on the next tick and would send it the rest
// of the way to its tick position. The camera is the frame of reference, so the
// cars would appear to slide backwards by the difference.
static D3DVECTOR CameraHeldPos{};
static D3DVECTOR CameraHeldLook{};
static D3DVECTOR CameraHeldAng{};
static bool CameraHeldValid = false;

// Alpha the last frame used, reused while the game is frozen so that everything
// reading it lands back on that same frame.
static float HeldAlpha = 1.0f;
static bool HeldAlphaValid = false;

// --- stage load-in scale ---
//
// DispStage does mxScale(1.0, stage_disp_scale, 1.0) to make new stages 
// rise out of the ground.
//
// CalcStageDispScale sets it from the player car's trip meter, so it 
// advances once per tick and the rise is steppy above 60fps. It is 
// linear in that trip meter within the 0..1 range, so lerping the scalar 
// itself is equivalent to interpolating its input.
//
// Must be unwound before the next tick: CalcStageDispScale's return value
// drives the stage streaming state machine in LoadNextStage, which also
// reads stage_disp_scale directly.
static float StageScalePrev = 0.0f;
static float StageScaleReal = 0.0f;
static bool StageScalePrevValid = false;
static bool StageScaleOverridden = false;

static void RestoreStageScale()
{
	if (!StageScaleOverridden)
		return;

	*Game::stage_disp_scale = StageScaleReal;
	StageScaleOverridden = false;
}

// --- HAM "cut the lines" ---
//
// ConnectBetweenCars bakes each linked pair's endpoints, rotation and line
// length from the two cars' position_14 once per tick; DispConnectBetweenCars
// draws the line and the 3D heart from those baked values, so they stall at
// tick rate.
//
// Re-baking would mean replicating ConnectBetweenCars' 2KB of connection
// logic, so interpolate its output instead - every field is a continuous
// function of the car positions. Unwound before the next tick because
// HeartCtrl_cut_line reads the table back to detect a cut.
static ConnectionEntry ConnPrev[ConnectionEntryCount]{};
static ConnectionEntry ConnReal[ConnectionEntryCount]{};
static bool ConnPrevValid = false;
static bool ConnOverridden = false;

// Per slot, because only the slots that were interpolated hold a captured tick
// value. Restoring a slot that was skipped writes back whatever pair last
// occupied it, which resurrects cut lines and links cars that are no longer
// beside each other.
static bool ConnEntryOverridden[ConnectionEntryCount]{};

// The heart above each line spins via a single global, advanced once per
// tick by ConnectBetweenCars. Interpolating it keeps the spin matching the
// now-smooth travel. Must be unwound before the next tick: the game's own
// update is a read-modify-write, so leaving an interpolated value there
// would make the spin rate drift.
static float HartRotPrev = 0.0f;
static float HartRotReal = 0.0f;
static bool HartRotPrevValid = false;
static bool HartRotOverridden = false;

static void RestoreConnections()
{
	if (HartRotOverridden)
	{
		*Game::hart_rot_f = HartRotReal;
		HartRotOverridden = false;
	}

	if (!ConnOverridden)
		return;

	for (int i = 0; i < ConnectionEntryCount; i++)
	{
		if (!ConnEntryOverridden[i])
			continue;

		Game::connection_tbl[i] = ConnReal[i];
		ConnEntryOverridden[i] = false;
	}

	ConnOverridden = false;
}

static void CaptureConnPrev()
{
	HartRotPrev = *Game::hart_rot_f;
	HartRotPrevValid = true;

	for (int i = 0; i < ConnectionEntryCount; i++)
		ConnPrev[i] = Game::connection_tbl[i];

	ConnPrevValid = true;
}

static void InterpolateConnections(float alpha)
{
	if (!ConnPrevValid)
		return;

	for (int i = 0; i < ConnectionEntryCount; i++)
	{
		auto& live = Game::connection_tbl[i];
		const auto& prev = ConnPrev[i];

		if (live.eventIdA == ConnectionUnusedId || live.eventIdB == ConnectionUnusedId)
			continue;

		// A pair that only just linked up has no meaningful previous state.
		if (prev.eventIdA != live.eventIdA || prev.eventIdB != live.eventIdB)
			continue;

		if (!ConnEntryOverridden[i])
		{
			ConnReal[i] = live;
			ConnEntryOverridden[i] = true;
			ConnOverridden = true;
		}

		const auto& real = ConnReal[i];

		LerpVec(live.posA, prev.posA, real.posA, alpha);
		LerpVec(live.posB, prev.posB, real.posB, alpha);
		live.rotX = LerpAngle(prev.rotX, real.rotX, alpha);
		live.rotY = LerpAngle(prev.rotY, real.rotY, alpha);
		live.lineScaleZ = LerpF(prev.lineScaleZ, real.lineScaleZ, alpha);
		live.heartScale = LerpF(prev.heartScale, real.heartScale, alpha);
	}
}

static void InterpolateHartRot(float alpha)
{
	if (!HartRotPrevValid)
		return;

	if (!HartRotOverridden)
		HartRotReal = *Game::hart_rot_f;

	// Shortest-arc: the spin wraps, so a plain lerp would unwind it
	// backwards across the seam.
	*Game::hart_rot_f = LerpAngle(HartRotPrev, HartRotReal, alpha);
	HartRotOverridden = true;
}

// --- HAM attached hearts ---
//
// AttachHeart bakes each heart's world position from its owner car's
// matrix_B0 during the tick; HeartDisp_car_heart then draws straight from
// those baked values. Once we interpolate matrix_B0 the bakes are stale, so
// the hearts sit at tick positions while the cars move smoothly.
//
// Re-bake them from the interpolated matrices, then put the tick values back
// before the next tick - HeartCtrl_car_heart measures these against the
// player position to decide when a heart is collected, so leaving
// interpolated data in place would shift collection timing.
static D3DVECTOR HeartWorldSaved[AttachHeartEntryCount][2]{};
static bool HeartOverridden = false;

// Only the entries the rebake actually wrote have a saved tick value; the rest
// hold whatever heart last used the slot.
static bool HeartEntryOverridden[AttachHeartEntryCount]{};

static void RestoreHeartWorld()
{
	if (!HeartOverridden)
		return;

	for (int i = 0; i < AttachHeartEntryCount; i++)
	{
		if (!HeartEntryOverridden[i])
			continue;

		auto& entry = Game::attach_heart_table[i];
		entry.world[0] = HeartWorldSaved[i][0];
		entry.world[1] = HeartWorldSaved[i][1];
		HeartEntryOverridden[i] = false;
	}

	HeartOverridden = false;
}

// Mirrors the bake loop inside AttachHeart, but only the transform - none of
// its allocation or entry-retirement bookkeeping, which must stay per-tick.
static void RebakeHeartWorld()
{
	for (int i = 0; i < AttachHeartEntryCount; i++)
	{
		auto& entry = Game::attach_heart_table[i];

		if (entry.eventId == AttachHeartUnusedId)
			continue;
		if ((Game::g_EventIsOpenFlag[entry.eventId] & 3) != 2)
			continue;

		auto* car = Game::event(entry.eventId)->data<EVWORK_CAR>();
		if (!car)
			continue;

		if (!HeartEntryOverridden[i])
		{
			HeartWorldSaved[i][0] = entry.world[0];
			HeartWorldSaved[i][1] = entry.world[1];
			HeartEntryOverridden[i] = true;
			HeartOverridden = true;
		}

		Game::mxPushLoadMatrix(&car->matrix_B0);
		for (int k = 0; k < 2; k++)
			if (entry.active[k])
				Game::mxCalcPoint(&entry.world[k], &entry.local[k]);
		Game::mxPopMatrix();
	}
}

// --- Car display lag ---
//
// CalcDispMatrix draws a car at lerp(disp_prev_pos_16C, position_14, alpha),
// so effects spawned from its tick position have to come back by the rest of
// that span to line up with it.
static constexpr int CarEventFirst = 8;  // the player; the other cars follow
static constexpr int CarEventCount = 24; // OcTireSmokeReq walks events 9..31
static constexpr int EventCount = 0x19A; // EventControl's walk; also the "unused" id

static bool CarJumped(const EVWORK_CAR* car)
{
	const float dx = car->position_14.x - car->disp_prev_pos_16C.x;
	const float dy = car->position_14.y - car->disp_prev_pos_16C.y;
	const float dz = car->position_14.z - car->disp_prev_pos_16C.z;
	return dx * dx + dy * dy + dz * dz > TeleportDistance * TeleportDistance;
}

// Alpha the car is actually drawn with: cars that are not replayed stay at
// their tick position.
static float CarDrawAlpha(const EVWORK_CAR* car, float alpha)
{
	return (!Debug.doCars || CarJumped(car)) ? 1.0f : alpha;
}

// Tests the event table rather than the car, so it is safe on a pointer whose
// event has since closed.
static bool CarStillOpen(const EVWORK_CAR* car)
{
	for (int id = 0; id < EventCount; id++)
	{
		if ((Game::g_EventIsOpenFlag[id] & 3) == 2 && Game::event(id)->data<EVWORK_CAR>() == car)
			return true;
	}
	return false;
}

static D3DVECTOR CarDrawLag(int eventId, float alpha)
{
	if (eventId < CarEventFirst || eventId >= CarEventFirst + CarEventCount)
		return {};
	if ((Game::g_EventIsOpenFlag[eventId] & 3) != 2)
		return {};

	const EVWORK_CAR* car = Game::event(eventId)->data<EVWORK_CAR>();
	if (!car)
		return {};

	const float back = 1.0f - CarDrawAlpha(car, alpha);
	return D3DVECTOR{
		(car->position_14.x - car->disp_prev_pos_16C.x) * back,
		(car->position_14.y - car->disp_prev_pos_16C.y) * back,
		(car->position_14.z - car->disp_prev_pos_16C.z) * back };
}

// --- Particles ---
//
// Every particle controller moves its particles once per tick, from
// pcds_funconly_mf under ParticleEfc_Ctrl, and particle_draw_quad reads the
// position and nothing else, so between ticks a particle holds still while the
// rest of the world glides.
//
// A particle that was alive before the last tick is drawn between its
// positions either side of it. That step is more than pos += vel: tyre smoke
// loses 4% of its velocity per tick and is pushed back out of the ground, so
// the recorded pair is the only reliable source.
//
// A particle born during the last tick has no earlier position. Its spawn
// point comes from the tick position of the car that emitted it, so it is
// moved back by that car's display lag to keep its distance from the drawn
// tyre. Tyre smoke from every car shares one source, so each birth is tagged
// with the car that requested it.
//
// Particles drawn by particle_draw_quad also grow and fade once per tick (tyre
// smoke adds to its size and rewrites its corner alphas from its remaining
// life), so their size and colours are lerped across the tick too.
//
// Unwound before the next tick: the controllers read pos back for their
// ground-plane test and their distance cull, and size and alpha are
// read-modify-write.

// particle_draw_quad clamps its own walk to this, so no source can exceed it.
static constexpr int NLPartMaxParticles = 512;

struct ParticleSlot
{
	// Before the last tick, and the tick values held while the drawn ones are
	// live. Size and colours are only kept for particle_draw_quad sources.
	D3DVECTOR prevPos;
	D3DVECTOR realPos;
	float prevSize;
	float realSize;
	uint32_t prevColor[4];
	uint32_t realColor[4];

	uint32_t bornTick;      // InterpTickCounter of the tick that spawned it
	uint8_t owner;          // event of the car it was emitted for
	bool prevLive;
	bool overridden;
	bool quadOverridden;
};
static ParticleSlot ParticleSlots[NLPartSourceCount][NLPartMaxParticles]{};

// Buffer each source had when prevPos was taken. A source set up again since
// then holds unrelated particles in the same slots.
static uint8_t* ParticlePrevBuffer[NLPartSourceCount]{};
static bool ParticlesOverridden = false;

// Event of the car whose tyre smoke OcTireSmokeReq_Sub is requesting.
static uint8_t SmokeOwner = CarEventFirst;

static int ParticleSlotCount(const NLPartSource& src)
{
	if (!src.particles || src.particleStride <= 0)
		return 0;
	return std::clamp(src.particleCount, 0, NLPartMaxParticles);
}

static NLPartParticle* ParticleAt(const NLPartSource& src, int i)
{
	return reinterpret_cast<NLPartParticle*>(src.particles + size_t(src.particleStride) * size_t(i));
}

static bool ParticleSourceIsQuad(const NLPartSource& src)
{
	return (src.flags & 7) == NLPartDrawQuad && src.particleStride >= int(sizeof(NLPartQuad));
}

static uint32_t LerpColor(uint32_t a, uint32_t b, float t)
{
	uint32_t out = 0;
	for (int shift = 0; shift < 32; shift += 8)
	{
		const float ca = float((a >> shift) & 0xFF);
		const float cb = float((b >> shift) & 0xFF);
		const int c = std::clamp(int(LerpF(ca, cb, t) + 0.5f), 0, 255);
		out |= uint32_t(c) << shift;
	}
	return out;
}

// nlParticleGetWork treats a null controller as a free slot and the draw tests
// the flags sign, so a particle has to pass both to be on screen.
static bool ParticleLive(const NLPartParticle* particle)
{
	return particle->ctrlFunc && particle->flags < 0;
}

static SafetyHookMid OcTireSmoke_hook = {};
static void OcTireSmoke_dest(SafetyHookContext& ctx)
{
	constexpr uintptr_t TireInfoPerCar = 0x5C * 4;

	const uintptr_t offset = ctx.eax - reinterpret_cast<uintptr_t>(Game::car_tire_info);
	SmokeOwner = uint8_t(CarEventFirst + std::min<uintptr_t>(offset / TireInfoPerCar, CarEventCount - 1));
}

static SafetyHookMid ParticleBorn_hook = {};
static void ParticleBorn_dest(SafetyHookContext& ctx)
{
	auto* particle = reinterpret_cast<uint8_t*>(ctx.edi);
	NLPartSource* src = *Game::g_p_partsrc;
	if (!particle || !src)
		return;

	const ptrdiff_t s = src - Game::nl_part_src;
	if (s < 0 || s >= NLPartSourceCount)
		return;

	const int count = ParticleSlotCount(*src);
	if (count == 0)
		return;

	const ptrdiff_t offset = particle - src->particles;
	if (offset < 0 || offset % src->particleStride != 0 || offset / src->particleStride >= count)
		return;

	ParticleSlot& slot = ParticleSlots[s][offset / src->particleStride];
	slot.bornTick = InterpTickCounter;

	// Other cars' smoke is the only effect not emitted for the player car.
	static void* const ocKemuInit = Module::exe_ptr(GameAddr::EFPTL_InitParticleCallBackOcKemu);
	slot.owner = src->bornFunc == ocKemuInit ? SmokeOwner : CarEventFirst;
}

static void CaptureParticlePrev()
{
	for (int s = 0; s < NLPartSourceCount; s++)
	{
		const NLPartSource& src = Game::nl_part_src[s];
		const int count = src.flags < 0 ? ParticleSlotCount(src) : 0;
		const bool quad = ParticleSourceIsQuad(src);
		ParticlePrevBuffer[s] = src.particles;

		for (int i = 0; i < NLPartMaxParticles; i++)
		{
			ParticleSlot& slot = ParticleSlots[s][i];
			slot.prevLive = false;
			if (i >= count)
				continue;

			const NLPartParticle* particle = ParticleAt(src, i);
			slot.prevLive = ParticleLive(particle);
			slot.prevPos = particle->pos;

			if (quad)
			{
				const auto* q = reinterpret_cast<const NLPartQuad*>(particle);
				slot.prevSize = q->size;
				memcpy(slot.prevColor, q->color, sizeof(slot.prevColor));
			}
		}
	}
}

static void RestoreParticles()
{
	if (!ParticlesOverridden)
		return;

	for (int s = 0; s < NLPartSourceCount; s++)
	{
		const NLPartSource& src = Game::nl_part_src[s];
		const int count = ParticleSlotCount(src);

		for (int i = 0; i < NLPartMaxParticles; i++)
		{
			ParticleSlot& slot = ParticleSlots[s][i];
			if (!slot.overridden)
				continue;

			if (i < count)
			{
				NLPartParticle* particle = ParticleAt(src, i);
				particle->pos = slot.realPos;

				if (slot.quadOverridden)
				{
					auto* q = reinterpret_cast<NLPartQuad*>(particle);
					q->size = slot.realSize;
					memcpy(q->color, slot.realColor, sizeof(slot.realColor));
				}
			}
			slot.overridden = false;
			slot.quadOverridden = false;
		}
	}

	ParticlesOverridden = false;
}

static void InterpolateParticles(float alpha)
{
	// Applying twice without a Reset in between would move an already moved
	// position.
	RestoreParticles();

	int sourcesSeen = 0;
	int lerped = 0;
	int newborn = 0;

	if (Debug.doParticles && Game::nl_part_src)
	{
		D3DVECTOR lag[CarEventCount];
		for (int k = 0; k < CarEventCount; k++)
			lag[k] = CarDrawLag(CarEventFirst + k, alpha);

		for (int s = 0; s < NLPartSourceCount; s++)
		{
			const NLPartSource& src = Game::nl_part_src[s];

			// Same test ParticleEfc_Ctrl and nlParticleDraw use to skip a source.
			const int count = ParticleSlotCount(src);
			if (src.flags >= 0 || count == 0)
				continue;

			sourcesSeen++;
			const bool prevValid = ParticlePrevBuffer[s] == src.particles;
			const bool quad = ParticleSourceIsQuad(src);

			for (int i = 0; i < count; i++)
			{
				NLPartParticle* particle = ParticleAt(src, i);
				if (!ParticleLive(particle))
					continue;

				ParticleSlot& slot = ParticleSlots[s][i];
				D3DVECTOR drawn;

				if (slot.bornTick == InterpTickCounter)
				{
					const D3DVECTOR& l = lag[slot.owner - CarEventFirst];
					drawn = D3DVECTOR{ particle->pos.x - l.x, particle->pos.y - l.y, particle->pos.z - l.z };
					newborn++;
				}
				else if (prevValid && slot.prevLive)
				{
					LerpVec(drawn, slot.prevPos, particle->pos, alpha);
					lerped++;

					if (quad)
					{
						auto* q = reinterpret_cast<NLPartQuad*>(particle);
						slot.realSize = q->size;
						memcpy(slot.realColor, q->color, sizeof(slot.realColor));
						slot.quadOverridden = true;

						q->size = LerpF(slot.prevSize, slot.realSize, alpha);
						for (int c = 0; c < 4; c++)
							q->color[c] = LerpColor(slot.prevColor[c], slot.realColor[c], alpha);
					}
				}
				else
				{
					continue;
				}

				slot.realPos = particle->pos;
				slot.overridden = true;
				ParticlesOverridden = true;
				particle->pos = drawn;
			}
		}
	}

#ifdef _DEBUG
	Debug.particleSourcesSeen = sourcesSeen;
	Debug.particlesLerped = lerped;
	Debug.particlesNewborn = newborn;
	if (const EVWORK_CAR* car = Game::pl_car())
	{
		const float dx = car->position_14.x - car->disp_prev_pos_16C.x;
		const float dy = car->position_14.y - car->disp_prev_pos_16C.y;
		const float dz = car->position_14.z - car->disp_prev_pos_16C.z;
		Debug.carDispLag = std::sqrt(dx * dx + dy * dy + dz * dz);
	}
#else
	(void)sourcesSeen; (void)lerped; (void)newborn;
#endif
}

// --- Tyre marks ---
//
// tire_mark_req lays the player's tyre marks once per tick, each a quad from
// the last point marked to the tyre's tick position, into ring buffers that
// tire_mark_disp draws whole. The quad laid in the last tick reaches where the
// tyre is at the end of that tick, ahead of where the car is drawn, so its
// leading edge is pulled back by the car's display lag. Older quads end where
// the tyre really was and stay put.
//
// Unwound before the next tick, so the buffers keep the points the game gave
// them.

// tire_mark_req lays at most one quad per tyre each tick.
static constexpr int TireMarkMaxQuadsPerTick = 8;

// Vertices tire_mark_req_sub builds from the tyre's current point; the other
// three sit on the previous one.
static constexpr int TireMarkLeadVerts[] = { 0, 1, 3 };

struct TireMarkLead
{
	TireMarkVertex* quad;
	D3DVECTOR realPos[std::size(TireMarkLeadVerts)];
};
static TireMarkLead TireMarkLeads[TireMarkMaxQuadsPerTick]{};
static int TireMarkLeadCount = 0;
static bool TireMarksOverridden = false;

static SafetyHookMid TireMarkSet_hook = {};
static void TireMarkSet_dest(SafetyHookContext& ctx)
{
	if (!InterpCollecting || TireMarkLeadCount >= TireMarkMaxQuadsPerTick)
		return;

	const int queue = reinterpret_cast<int*>(ctx.esp)[2]; // [esp]=retaddr, [1]=quad
	if (queue < 0 || queue >= TireMarkQueueCount)
		return;

	const TireMarkQueue& q = Game::tire_mark_queue[queue];
	if (!q.quads || q.writeIndex < 0 || q.writeIndex >= q.quadCount)
		return;

	TireMarkLeads[TireMarkLeadCount++].quad = q.quads + size_t(q.writeIndex) * TireMarkQuadVerts;
}

static void RestoreTireMarks()
{
	if (!TireMarksOverridden)
		return;

	for (int i = 0; i < TireMarkLeadCount; i++)
	{
		const TireMarkLead& lead = TireMarkLeads[i];
		for (size_t k = 0; k < std::size(TireMarkLeadVerts); k++)
			lead.quad[TireMarkLeadVerts[k]].pos = lead.realPos[k];
	}

	TireMarksOverridden = false;
}

static void InterpolateTireMarks(float alpha)
{
	RestoreTireMarks();

#ifdef _DEBUG
	Debug.tireMarkQuads = TireMarkLeadCount;
#endif

	if (!Debug.doTireMarks || TireMarkLeadCount == 0)
		return;

	const D3DVECTOR lag = CarDrawLag(CarEventFirst, alpha);

	for (int i = 0; i < TireMarkLeadCount; i++)
	{
		TireMarkLead& lead = TireMarkLeads[i];
		for (size_t k = 0; k < std::size(TireMarkLeadVerts); k++)
		{
			D3DVECTOR& pos = lead.quad[TireMarkLeadVerts[k]].pos;
			lead.realPos[k] = pos;
			pos.x -= lag.x;
			pos.y -= lag.y;
			pos.z -= lag.z;
		}
	}

	TireMarksOverridden = true;
}

// --- Heart Attack mission sprites (hit the ghosts etc) ---
//
// The sprites a Heart Attack mission draws over a car are projected by
// sprani_play_ae_auth_3dpos_pers from that car's position_14, which is the tick
// position. Each hook hands it the position the car is drawn at instead, the
// same lerp CalcDispMatrix makes for the car's translation. The point is
// projected straight away, so one scratch vector per hook is enough.
//
// No check against FramerateInterpolation is needed: at an alpha of 1.0 the
// game's own position_14 is passed through untouched.
static uintptr_t MissionSpriteDispPos(uintptr_t esi, D3DVECTOR& scratch)
{
	auto* car = reinterpret_cast<EVWORK_CAR*>(esi);
	const float alpha = CarDrawAlpha(car, Game::GetInterpAlpha());
	if (alpha >= 1.0f)
		return reinterpret_cast<uintptr_t>(&car->position_14);

	LerpVec(scratch, car->disp_prev_pos_16C, car->position_14, alpha);
	return reinterpret_cast<uintptr_t>(&scratch);
}

static SafetyHookMid HeartDispBumpPos_hook = {};
static void HeartDispBumpPos_dest(SafetyHookContext& ctx)
{
	static D3DVECTOR scratch;
	ctx.ecx = MissionSpriteDispPos(ctx.esi, scratch);
}

static SafetyHookMid SumoHeartBumpPos_hook = {};
static void SumoHeartBumpPos_dest(SafetyHookContext& ctx)
{
	static D3DVECTOR scratch;
	ctx.eax = MissionSpriteDispPos(ctx.esi, scratch);
}

// This one copies through the register into a stack vector and then raises y
// for the marker's bob, so the bob stays on top of the drawn position.
static SafetyHookMid SumoHeartMarkerPos_hook = {};
static void SumoHeartMarkerPos_dest(SafetyHookContext& ctx)
{
	static D3DVECTOR scratch;
	ctx.edx = MissionSpriteDispPos(ctx.esi, scratch);
}

// The true (tick) values, saved while the interpolated ones are live.
static D3DVECTOR CameraRealPos{};
static D3DVECTOR CameraRealLook{};
static D3DVECTOR CameraRealAng{};
static bool CameraOverridden = false;

// Put the real values back. Must happen before the next tick runs:
// CalcEyeLookPos reads cam_pos_F8 back as an input (it clamps against its
// own previous value), so leaving interpolated data in place would feed
// back into the camera's smoothing and drift. With no camera left the
// override is dropped, so it can never be written into the next one.
static void RestoreCameraReal(EvWorkCamera* cam)
{
	if (!CameraOverridden)
		return;

	if (cam)
	{
		cam->cam_pos_F8 = CameraRealPos;
		cam->look_pos_104 = CameraRealLook;
		cam->cam_ang_128 = CameraRealAng;
	}
	CameraOverridden = false;
}

// Whether the camera's last tick changed any of the values it is interpolated
// on. The pause menu stops the camera's Ctrl along with everything else.
static bool CameraMovedLastTick()
{
	EvWorkCamera* cam = Game::camera();
	if (!cam || !CameraPrevValid)
		return false;

	const D3DVECTOR& pos = CameraOverridden ? CameraRealPos : cam->cam_pos_F8;
	const D3DVECTOR& look = CameraOverridden ? CameraRealLook : cam->look_pos_104;
	const D3DVECTOR& ang = CameraOverridden ? CameraRealAng : cam->cam_ang_128;

	return memcmp(&pos, &CameraPrevPos, sizeof(pos)) != 0
		|| memcmp(&look, &CameraPrevLook, sizeof(look)) != 0
		|| memcmp(&ang, &CameraPrevAng, sizeof(ang)) != 0;
}

static void CaptureCameraPrev(EvWorkCamera* cam)
{
	CameraPrevPos = cam->cam_pos_F8;
	CameraPrevLook = cam->look_pos_104;
	CameraPrevAng = cam->cam_ang_128;
	CameraPrevValid = true;
}

// Cars replayed by the most recent frame that had any. While the game is frozen
// no car runs its Ctrl, so InterpCars comes back empty, but the matrices still
// have to be rebuilt each frame because Reset put the tick values back.
static std::vector<EVWORK_CAR*> ReplayCars;

// Each replayed car's tick matrix_B0, put back before the next tick. ModeControl
// runs ahead of every event, and events in lower slots run ahead of the cars,
// so either would otherwise read the previous frame's drawn matrix.
struct CarMatrixEntry { EVWORK_CAR* car; D3DMATRIX real; };
static std::vector<CarMatrixEntry> CarMatrixReal;

static void RestoreCarMatrices()
{
	for (const CarMatrixEntry& e : CarMatrixReal)
		e.car->matrix_B0 = e.real;
	CarMatrixReal.clear();
}

static SafetyHookInline CalcDispMatrix_hook = {};
static void __cdecl CalcDispMatrix_dest(EVWORK_CAR* car)
{
	// CalcDispMatrix is also called mid-tick by push_out_by_time (twice)
	// and PlWrecker, so the same car can legitimately arrive more than
	// once per tick - dedupe.
	if (InterpCollecting && car)
	{
		if (std::find(InterpCars.begin(), InterpCars.end(), car) == InterpCars.end())
			InterpCars.push_back(car);
	}

	CalcDispMatrix_hook.ccall(car);
}

// Debug logging.
static constexpr int InterpLogMaxLines = 180;
static int InterpLogCount = 0;

static bool InterpLogActive()
{
	return Settings::FramerateInterpolationDebugLog && InterpLogCount < InterpLogMaxLines;
}

void AfterTicks(double qpcFreqMs)
{
	// The camera path dereferences the player car, and neither is valid
	// outside of gameplay. Drop the cached camera prev-state too, so we
	// never restore a stale one across a mode change - we patched out the
	// game's own snap-guard, so nothing else would catch it.
	if (!Game::is_in_game())
	{
		// Restore before dropping the cached prev-state, otherwise an override
		// stays applied with nothing left that would undo it.
		Reset();

		ConnPrevValid = false;
		HartRotPrevValid = false;
		StageScalePrevValid = false;
		CameraPrevValid = false;
		CameraHeldValid = false;
		HeldAlphaValid = false;
		ReplayCars.clear();
		OsoDynPrevCount = 0; // object pointers do not survive a mode change
		OsoCommonCount = 0;
		OsoCommonPending = nullptr;
		return;
	}

	const bool logThis = InterpLogActive();

	// Sub-tick remainder left by CalcNumUpdatesToRun, in QPC ticks.
	int64_t remainder = *Game::frameskip_remainder;
	double qpcFreq = qpcFreqMs * 1000.0;

	if (qpcFreq <= 0.0)
	{
		*Game::g_InterpAlpha = 1.0f;
		return;
	}

	float alpha = float((double(remainder) * 60.0) / qpcFreq);
	alpha = std::clamp(alpha, 0.0f, 1.0f);

	// Debug override for bisecting interpolation artifacts. >= 0 forces a
	// fixed alpha; 1.0 makes the replay value-identical to vanilla, so any
	// artifact that survives it is caused by the extra CalcDispMatrix call
	// rather than by the interpolated value.
	if (Settings::FramerateInterpolationDebugAlpha >= 0.0f)
		alpha = std::clamp(Settings::FramerateInterpolationDebugAlpha.get(), 0.0f, 1.0f);

	// No car running its Ctrl and a camera that did not move means the game is
	// frozen, as it is under the pause menu, and the last frame is still what
	// should be on screen. Objects whose prev-state the game also stopped
	// refreshing keep a stale one, and lerping that against a frozen current with
	// a fresh alpha every frame would make them jitter. Reusing the last frame's
	// alpha keeps everything reproducing that frame instead.
	const bool frozen = InterpCars.empty() && !CameraMovedLastTick();
	if (frozen && HeldAlphaValid)
	{
		alpha = HeldAlpha;
	}
	else
	{
		HeldAlpha = alpha;
		HeldAlphaValid = true;
	}

	// From here until the next tick, everything renders at this alpha.
	*Game::g_InterpAlpha = alpha;

	// The alpha actually in force: sub_4493E0 returns a hard 1.0 during
	// autoscenes, and everything we interpolate must agree with whatever
	// CalcDispMatrix used, or one thing slides while another is frozen.
	const float effectiveAlpha = Game::GetInterpAlpha();

#ifdef _DEBUG
	Debug.alpha = alpha;
	Debug.effectiveAlpha = effectiveAlpha;
	Debug.carsReplayed = 0;
#endif

	if (!InterpCars.empty())
	{
		ReplayCars = InterpCars;
	}
	else if (frozen)
	{
		ReplayCars.erase(std::remove_if(ReplayCars.begin(), ReplayCars.end(),
			[](EVWORK_CAR* car) { return !CarStillOpen(car); }), ReplayCars.end());
	}
	else
	{
		ReplayCars.clear();
	}

	// A frame without a tick still holds the drawn matrices from the last one.
	RestoreCarMatrices();

	for (EVWORK_CAR* car : ReplayCars)
	{
		if (!car || !Debug.doCars || CarJumped(car))
			continue;

#ifdef _DEBUG
		Debug.carsReplayed++;
#endif

		// CalcDispMatrix writes matrix_B0 (display, which we want moved)
		// but also field_D28, a derived world point that gameplay reads:
		// GetForceFromCar (physics), IsHitCar (collision), CheckGoal,
		// OsoRing_Ctrl. Replaying per rendered frame would leave the
		// interpolated - i.e. up to a tick stale - position in there for the
		// next tick's collision and force maths to consume, which can shove
		// a car around. Keep the tick's value.
		const D3DVECTOR realD28 = car->field_D28;
		CarMatrixReal.push_back({ car, car->matrix_B0 });

		Game::CalcDispMatrix(car);

		car->field_D28 = realD28;
	}

	// Attached hearts are baked from matrix_B0 too.
	if (Debug.doHearts)
		RebakeHeartWorld();

	// "Cut the lines" endpoints are baked from raw car positions.
	if (Debug.doConnections)
	{
		InterpolateConnections(effectiveAlpha);
		InterpolateHartRot(effectiveAlpha);
	}

	// Particles and tyre marks only change on a tick, so without these they
	// lead the rest of the world by up to a tick.
	InterpolateParticles(effectiveAlpha);
	InterpolateTireMarks(effectiveAlpha);

	// Stage load-in scale. Only the rise is continuous: CalcStageDispScale
	// drops straight from 1.0 to 0.0 when the next stage comes into range, and
	// LoadNextStage / Area_Init reset it to 0.0.
	RestoreStageScale();
	if (Debug.doStageScale && StageScalePrevValid && *Game::stage_disp_scale > StageScalePrev)
	{
		StageScaleReal = *Game::stage_disp_scale;
		*Game::stage_disp_scale = LerpF(StageScalePrev, StageScaleReal, effectiveAlpha);
		StageScaleOverridden = true;
	}

	// Characters ride the car's matrix, but their own matrix was baked from
	// it during the tick - rebake it now that matrix_B0 has moved.
	for (const CharEntry& e : InterpChars)
	{
		if (e.car && e.rob)
			Game::CalcCharMatrix(e.car, e.rob, e.index);
	}

	if (logThis)
	{
		InterpLogCount++;

		EVWORK_CAR* pc = Game::pl_car();
		spdlog::info("interp #{} alpha={:.4f} rem={} cars={} prevValid={} cam={} plcar={}",
			InterpLogCount, alpha, remainder, InterpCars.size(),
			CameraPrevValid ? 1 : 0, fmt::ptr(Game::camera()), fmt::ptr(pc));

		if (pc)
		{
			spdlog::info("  car pos=({:.3f},{:.3f},{:.3f}) prev=({:.3f},{:.3f},{:.3f}) drawnB0=({:.3f},{:.3f},{:.3f})",
				pc->position_14.x, pc->position_14.y, pc->position_14.z,
				pc->disp_prev_pos_16C.x, pc->disp_prev_pos_16C.y, pc->disp_prev_pos_16C.z,
				pc->matrix_B0._41, pc->matrix_B0._42, pc->matrix_B0._43);
		}

		if (!CameraPrevValid)
			spdlog::info("  cam SKIPPED: CameraPrevValid=0 (snapshot never ran)");
		else if (!Game::camera())
			spdlog::info("  cam SKIPPED: Game::camera() null");
		else if (!Game::pl_car())
			spdlog::info("  cam SKIPPED: pl_car null");
	}

	// The camera must be interpolated in lockstep with the cars. Cars move
	// smoothly in world space, but the camera is the frame of reference -
	// if it only steps at tick rate, the car appears to jump back and forth
	// on screen every frame even though its world motion is correct.
	//
	// Restore the pre-tick cache first so sub_482F20 sees prev != cur.
	if (CameraPrevValid && Debug.doCamera)
	{
		EvWorkCamera* cam = Game::camera();
		if (cam && Game::pl_car())
		{
			// Stash the real values
			if (!CameraOverridden)
			{
				CameraRealPos = cam->cam_pos_F8;
				CameraRealLook = cam->look_pos_104;
				CameraRealAng = cam->cam_ang_128;
				CameraOverridden = true;
			}

			// Local copy so the teleport guard below can force it to 1.0
			// for this frame without affecting anything else.
			float camAlpha = effectiveAlpha;

			// sub_482F20 has a teleport guard of its own, but its lerp is forced
			// to the identity below so it never fires. Race starts and
			// camera-mode changes (Camera_Ctrl_SingleStart / VsStart) cut the
			// camera hard.
			const float dz = CameraRealPos.z - CameraPrevPos.z;
			const float dy = CameraRealPos.y - CameraPrevPos.y;
			const float dx = CameraRealPos.x - CameraPrevPos.x;
			if ((dx * dx + dy * dy + dz * dz) > TeleportDistance * TeleportDistance)
				camAlpha = 1.0f;

			// While frozen the cars reproduce the last frame, so the camera has to
			// as well.
			if (!frozen || !CameraHeldValid)
			{
				LerpVec(CameraHeldPos, CameraPrevPos, CameraRealPos, camAlpha);
				LerpVec(CameraHeldLook, CameraPrevLook, CameraRealLook, camAlpha);
				CameraHeldAng.x = LerpAngle(CameraPrevAng.x, CameraRealAng.x, camAlpha);
				CameraHeldAng.y = LerpAngle(CameraPrevAng.y, CameraRealAng.y, camAlpha);
				CameraHeldAng.z = LerpAngle(CameraPrevAng.z, CameraRealAng.z, camAlpha);
				CameraHeldValid = true;
			}

			cam->cam_pos_F8 = CameraHeldPos;
			cam->look_pos_104 = CameraHeldLook;
			cam->cam_ang_128 = CameraHeldAng;

			// Force sub_482F20's own lerp to the identity so it simply
			// builds the view matrix from the values we just wrote.
			*Game::g_InterpAlpha = 1.0f;
			Game::CalcCameraMatrix(cam);
			*Game::g_InterpAlpha = alpha;

			// Deliberately leave the interpolated values live through the
			// render phase, so anything else that reads the camera position
			// while drawing (culling, billboards, flares) agrees with the
			// view matrix. RestoreCameraReal puts them back at the next tick.

			if (logThis)
			{
				spdlog::info("  cam={} prev=({:.3f},{:.3f},{:.3f}) cur=({:.3f},{:.3f},{:.3f}) lerp=({:.3f},{:.3f},{:.3f}) d_prev_cur={:.4f}",
					fmt::ptr(cam),
					CameraPrevPos.x, CameraPrevPos.y, CameraPrevPos.z,
					CameraRealPos.x, CameraRealPos.y, CameraRealPos.z,
					cam->cam_pos_F8.x, cam->cam_pos_F8.y, cam->cam_pos_F8.z,
					sqrtf((CameraRealPos.x - CameraPrevPos.x) * (CameraRealPos.x - CameraPrevPos.x)
						+ (CameraRealPos.y - CameraPrevPos.y) * (CameraRealPos.y - CameraPrevPos.y)
						+ (CameraRealPos.z - CameraPrevPos.z) * (CameraRealPos.z - CameraPrevPos.z)));

				spdlog::info("  view140 t=({:.3f},{:.3f},{:.3f})  prevPrevCache=({:.3f},{:.3f},{:.3f})",
					cam->d3dmatrix140._41, cam->d3dmatrix140._42, cam->d3dmatrix140._43,
					*reinterpret_cast<float*>(reinterpret_cast<uint8_t*>(cam) + 0x390),
					*reinterpret_cast<float*>(reinterpret_cast<uint8_t*>(cam) + 0x394),
					*reinterpret_cast<float*>(reinterpret_cast<uint8_t*>(cam) + 0x398));
			}
		}
	}

	// g_InterpAlpha deliberately left at the fractional value here.
	//
	// Six functions read it via sub_4493E0, split by phase:
	//
	//   CalcDispMatrix    (tick)   per-tick prev-state lerp - cars
	//   sub_482F20        (tick)   per-tick prev-state lerp - camera
	//   OsoWing_Ctrl      (tick)
	//   ExecPhysics       (tick)   <- physics, must see 1.0
	//   LensFlare_Disp    (render)
	//   OsoDynamics_Disp  (render)
	//
	// We reset g_InterpAlpha before the tick functions are run, so they
	// always run like vanilla game, but the two render functions run
	// after our interp hook, we can pass the real g_InterpAlpha value
	// for them to use for their own interpolation code.
}

// The attached hearts ("catch the hearts") animate from a uint16 tick counter:
//
//   movsx ecx, word ptr [esi+2Ch]   ; counter, +1 per tick via AttachHeart
//   imul  ecx, 444h                 ; integer multiply, before any float
//   call  Long2Float
//   fmul  flt_628254                ; x 2pi/65536   -> ~6 degrees per tick
//
// That angle drives the spin (mxRotateY), the bob height and the squash/stretch
// (all from Sinf of it), so all three step at tick rate.
//
// It cannot be interpolated the way everything else here is as the phase lives in
// an integer field, so there is no sub-tick value to write - counter + round(alpha)
// is just the same step taken early. Instead we intercept the computed angle.
//
// ebp holds it at the push below and survives the Sinf call (callee-saved), so
// it is still live for mxRotateY afterwards - one hook covers all three. And
// because AttachHeart always increments by exactly 1, the interpolated phase is
// simply (counter - 1 + alpha); no per-entry prev-state is needed.
//
static SafetyHookMid HeartPulse_hook = {};
static void HeartPulse_dest(SafetyHookContext& ctx)
{
	if (!Settings::FramerateInterpolation)
		return;

	const float alpha = Game::GetInterpAlpha();

	// esi points 0x2C into the entry, so the counter sits at esi+0x2C.
	const int16_t counter = *reinterpret_cast<int16_t*>(ctx.esi + 0x2C);

	constexpr float AngleStep = 0x444 * 9.58738019107841e-05f; // matches flt_628254
	const float angle = (float(counter) - (1.0f - alpha)) * AngleStep;

	ctx.ebp = *reinterpret_cast<const uint32_t*>(&angle);
}

//
// Entry points used by the replaced game loop.
//

// Puts back every value AfterTicks wrote into the game and returns the alpha to
// 1.0. Each step does nothing when that value is not currently overridden, so
// this is safe to call at any point.
void Reset()
{
	// sub_4493E0 hands this alpha to ExecPhysics as well as to the display
	// matrix builders, so a fractional value left behind changes how the game
	// runs rather than only how it looks.
	*Game::g_InterpAlpha = 1.0f;

	RestoreCameraReal(Game::camera());
	RestoreCarMatrices();
	RestoreHeartWorld();
	RestoreConnections();
	RestoreParticles();
	RestoreTireMarks();
	RestoreStageScale();
}

void BeforeTick()
{
	// Restoring happens whatever FramerateInterpolation is set to. It can change
	// between frames, and a value already written into the game still has to be
	// put back before tick code reads it.
	Reset();

	if (Settings::FramerateInterpolation)
	{
		// Keep the restored values as the prev side of the next frame's lerp.
		if (EvWorkCamera* cam = Game::camera())
			CaptureCameraPrev(cam);

		CaptureConnPrev();

		StageScalePrev = *Game::stage_disp_scale;
		StageScalePrevValid = true;

		CaptureParticlePrev();
	}

	// Drives the prev<-cur shift for objects we track ourselves, so it happens
	// once per tick rather than once per rendered frame.
	InterpTickCounter++;

	// Rebuild the per-tick object lists. Cleared per iteration so the final
	// tick's set is what we replay against.
	InterpCars.clear();
	InterpChars.clear();
	TireMarkLeadCount = 0;
	InterpCollecting = true;
}

void AfterTick()
{
	InterpCollecting = false;
}

bool Apply()
{
	// Track which cars are live each tick so we can replay CalcDispMatrix over
	// them on non-tick frames.
	CalcDispMatrix_hook = safetyhook::create_inline(Module::exe_ptr(GameAddr::CalcDispMatrix), CalcDispMatrix_dest);
	if (!CalcDispMatrix_hook)
		return false;

	// In-car characters, whose baked base matrix must be rebuilt once the car
	// matrices move.
	CalcCharMatrix_hook = safetyhook::create_mid(Module::exe_ptr(GameAddr::CalcCharMatrix), CalcCharMatrix_dest);
	if (!CalcCharMatrix_hook)
		return false;

	// Oso objects: supply a per-tick prev-state to OsoDynamics_Disp, whose own
	// writeback advances once per rendered frame.
	OsoDynCtrl_hook = safetyhook::create_mid(Module::exe_ptr(GameAddr::OsoDynamics_Ctrl), OsoDynCtrl_dest);
	OsoDynDisp_hook = safetyhook::create_mid(Module::exe_ptr(GameAddr::OsoDynamics_Disp), OsoDynDisp_dest);
	if (!OsoDynCtrl_hook || !OsoDynDisp_hook)
		return false;

	// OsoCommonFunc_Disp has no interpolation of its own: substitute an
	// interpolated matrix across the mxPushLoadMatrix call, then put the real
	// one straight back.
	OsoCommonDisp_hook = safetyhook::create_mid(Module::exe_ptr(GameAddr::OsoCommon_PushMatrix), OsoCommonDisp_dest);
	OsoCommonPost_hook = safetyhook::create_mid(Module::exe_ptr(GameAddr::OsoCommon_AfterPush), OsoCommonPost_dest);
	if (!OsoCommonDisp_hook || !OsoCommonPost_hook)
		return false;

	// Attached-heart pulse: rewrite the computed animation angle in-register.
	HeartPulse_hook = safetyhook::create_mid(Module::exe_ptr(GameAddr::HeartDisp_PulseAngle), HeartPulse_dest);
	if (!HeartPulse_hook)
		return false;

	// Particles: record the tick each one is born in and the car it belongs to.
	ParticleBorn_hook = safetyhook::create_mid(Module::exe_ptr(GameAddr::nlParticleBorn), ParticleBorn_dest);
	OcTireSmoke_hook = safetyhook::create_mid(Module::exe_ptr(GameAddr::OcTireSmokeReq_Sub), OcTireSmoke_dest);
	if (!ParticleBorn_hook || !OcTireSmoke_hook)
		return false;

	// Tyre marks: record the quads laid each tick.
	TireMarkSet_hook = safetyhook::create_mid(Module::exe_ptr(GameAddr::tire_mark_set_quere), TireMarkSet_dest);
	if (!TireMarkSet_hook)
		return false;

	// Heart Attack mission markers: hand the sprite the car's drawn position.
	HeartDispBumpPos_hook = safetyhook::create_mid(Module::exe_ptr(GameAddr::HeartDispBump_SpritePos), HeartDispBumpPos_dest);
	SumoHeartBumpPos_hook = safetyhook::create_mid(Module::exe_ptr(GameAddr::SumoHeartBump_SpritePos), SumoHeartBumpPos_dest);
	SumoHeartMarkerPos_hook = safetyhook::create_mid(Module::exe_ptr(GameAddr::SumoHeartMarker_SpritePos), SumoHeartMarkerPos_dest);
	if (!HeartDispBumpPos_hook || !SumoHeartBumpPos_hook || !SumoHeartMarkerPos_hook)
		return false;

	InterpCars.reserve(32);
	ReplayCars.reserve(32);
	CarMatrixReal.reserve(32);
	InterpChars.reserve(8);
	return true;
}

}
