#include <stddef.h> /* For NULL */
#include <stdint.h> /* For uint8_t, uint16_t, uint32_t */
#include <math.h>   /* For atan2, cos, exp, fabs, sin, sqrt */
#include <string.h> /* For memset, strcpy */

#include <re_common.h>       /* For ARRAY_SIZE, CLAMP */
#include <chlasm/LHSample.h> /* For enum LH_SAMPLE */

#include <Lionhead/LH3DLib/development/Glow.h>       /* For class GlowManager, class VolLightManager */
#include <Lionhead/LH3DLib/development/LH3DCamera.h> /* For struct LH3DCamera */
#include <Lionhead/LH3DLib/development/LH3DColor.h> /* For LH3D_COLOR_RGB_MASK, LH3D_COLOR_WHITE, LH3D_BLEND_COLOR, LH3D_SCALE_COLOR */
#include <Lionhead/LH3DLib/development/LH3DIsland.h>        /* For class LH3DIsland */
#include <Lionhead/LH3DLib/development/LH3DLevelOfDetail.h> /* For struct LH3DLevelOfDetail */
#include <Lionhead/LH3DLib/development/LH3DLine.h>          /* For class LH3DLine */
#include <Lionhead/LH3DLib/development/LH3DMaterial.h>      /* For struct LH3DMaterial */
#include <Lionhead/LH3DLib/development/LH3DMath.h>          /* For PI_F, TWO_PI, HALF_PI_F */
#include <Lionhead/LH3DLib/development/LH3DMem.h>           /* For struct LH3DMem */
#include <Lionhead/LH3DLib/development/LH3DMesh.h>          /* For struct LH3DMesh */
#include <Lionhead/LH3DLib/development/LH3DObject.h>        /* For class LH3DObject */
#include <Lionhead/LH3DLib/development/LH3DPrimitive.h>     /* For class LH3DPrimitive */
#include <Lionhead/LH3DLib/development/LH3DRender.h>        /* For struct LH3DRender */
#include <Lionhead/LH3DLib/development/LH3DStaticObject.h>  /* For class LH3DStaticObject */
#include <Lionhead/LH3DLib/development/LH3DTech.h>          /* For struct LH3DTech */
#include <Lionhead/LH3DLib/development/LH3DTechHelpers.h>   /* For TransformToClipping, SetClipFlags */
#include <Lionhead/LH3DLib/development/LH3DTexture.h>       /* For struct LH3DTexture */
#include <Lionhead/LHFile/ver3.0/LHOSFile.h>                /* For LHFileLength, LHLoadData */
#include <Lionhead/LHLib/ver5.0/LHSystem.h>                 /* For struct LHSystem */
#include <Lionhead/LHLib/ver5.0/LHWin.h>                    /* For NEW */

#include "Audio.h"       /* For class GAudio */
#include "ControlMap.h"  /* For struct ControlMap */
#include "Game.h"        /* For class GGame */
#include "Global.h"      /* For struct GGlobal */
#include "InnerCamera.h" /* For struct InnerCamera */
#include "MiniMap.h"     /* For class MiniMap */
#include "Temple.h"      /* For struct Temple */
#include "TempleRoom.h"  /* For struct InnerRoom */

#ifdef VERSION_BW1W100
#define INNER_CAMERA_FLOOR_EPSILON 0.01f
#else
#define INNER_CAMERA_FLOOR_EPSILON 0.01
#endif
#define INNER_CAMERA_MILLISECONDS_PER_SECOND 1000.0f
#define INNER_CAMERA_INTRO_DOOR_DELAY        0.4f
#define INNER_CAMERA_INTRO_CLOSE_SPEED       1.6f
#define INNER_CAMERA_INTRO_BLEND_IN          2.0f
#define INNER_CAMERA_INTRO_BLEND_OUT         1.0f
#define INNER_CAMERA_INTRO_SETTLE_TIME       0.5f
#define INNER_CAMERA_DOOR_APPROACH_TIME      1.5f
#define INNER_CAMERA_DOOR_PASSAGE_TIME       7.0f
#define INNER_CAMERA_DOOR_DURATION           5.0f
#define INNER_CAMERA_DOOR_ZOOM_TIME          3.0f
#define INNER_CAMERA_FLY_ACCELERATION        50.0f
#define INNER_CAMERA_TURN_ACCELERATION       0.1f
#define INNER_CAMERA_FLY_DAMPING             2.0f
#define INNER_CAMERA_FLY_FOCUS_DISTANCE      10.0f
#define INNER_CAMERA_HIT_NEAR_DISTANCE       16.0f
#define INNER_CAMERA_DOOR_MIN_HEIGHT         7.0f
#define INNER_CAMERA_DOOR_MAX_HEIGHT         23.0f
#define INNER_CAMERA_DOOR_ANGLE_OFFSET       (TWO_PI + INNER_CAMERA_DOOR_CENTRE / 2)
#define INNER_CAMERA_DOOR_SLOT_ANGLE         (PI_F / 4)
#define INNER_CAMERA_DOOR_CENTRE             0.35f
#define INNER_CAMERA_DOOR_WIDE_MARGIN        0.1f
#define INNER_CAMERA_DOOR_NARROW_MARGIN      0.13f
#define INNER_CAMERA_DOOR_SLOTS              8

#define INNER_ROOM_DOOR_OPEN_ANGLE    (PI_F * 2 / 9)
#define INNER_ROOM_DOOR_END_POSITION  2.0f
#define INNER_ROOM_DOOR_FAST_SPEED    2.0f
#define INNER_ROOM_DOOR_OPEN_POSITION 1.0f
#define INNER_ROOM_DOOR_REOPEN_MARGIN 0.01f
#define INNER_ROOM_NUM_DOOR_MATRICES  32
#define INNER_ROOM_DEFAULT_RADIUS     45.0f

#define MINI_MAP_STRIP_ROWS             4
#define MINI_MAP_RADIUS                 11.0f
#define MINI_MAP_MISSING_TEXTURE_COLOUR 0xf0c0
#define MINI_MAP_FULL_VISIBILITY        0xff

inline void PlayDoorSound(unsigned long sample)
{
	GGlobal::Global.audio->PlaySoundEffect(NULL, sample, LH_SAMPLE_PLAY_TYPE_ONCE, 0, false, false,
	                                       AUDIO_SFX_BANK_TYPE_IN_GAME);
}

inline void MirrorObject(LH3DObject* object)
{
	object->matrix.PreScale(1.0f, -1.0f, 1.0f);
}

// BW1W120 00794fb0 BW1M119 inlined
void CloseDoor(int door, float speed);

int InnerRoom::CurrentDoor = -1;

#if defined(VERSION_BW1W120) || defined(VERSION_BW1W130) || defined(VERSION_BW1WCI)
#define TEMPLE_CIRCLE_SEGMENTS 32

// BW1W120 00794ae0 BW1M119 null
void DrawCircleXZ(LHPoint& centre, float radius, float offset, LH3DColor* colour);
// BW1W120 00794b90 BW1M119 null
void DrawCircleXY(LHPoint& centre, float radius, float offset, LH3DColor* colour);
// BW1W120 00794c40 BW1M119 null
void DrawCircleYZ(LHPoint& centre, float radius, float offset, LH3DColor* colour);
// BW1W120 00794cf0 BW1M119 null
void DrawSphere(LHPoint& centre, float radius, LH3DColor* colour);

void DrawCircleXZ(LHPoint& centre, float radius, float offset, LH3DColor* colour)
{
	LHPoint previous = LHPoint(0.0f, offset, radius) + centre;
	for (int i = 1; i <= TEMPLE_CIRCLE_SEGMENTS; i++)
	{
		float   angle = i * (TWO_PI / TEMPLE_CIRCLE_SEGMENTS);
		LHPoint next = LHPoint(sin(angle) * radius, offset, cos(angle) * radius) + centre;
		LH3DLine::AddLine(previous, next, colour, NULL);
		previous = next;
	}
}

void DrawCircleXY(LHPoint& centre, float radius, float offset, LH3DColor* colour)
{
	LHPoint previous = LHPoint(0.0f, radius, offset) + centre;
	for (int i = 1; i <= TEMPLE_CIRCLE_SEGMENTS; i++)
	{
		float   angle = i * (TWO_PI / TEMPLE_CIRCLE_SEGMENTS);
		LHPoint next = LHPoint(sin(angle) * radius, cos(angle) * radius, offset) + centre;
		LH3DLine::AddLine(previous, next, colour, NULL);
		previous = next;
	}
}

void DrawCircleYZ(LHPoint& centre, float radius, float offset, LH3DColor* colour)
{
	LHPoint previous = LHPoint(offset, 0.0f, radius) + centre;
	for (int i = 1; i <= TEMPLE_CIRCLE_SEGMENTS; i++)
	{
		float   angle = i * (TWO_PI / TEMPLE_CIRCLE_SEGMENTS);
		LHPoint next = LHPoint(offset, sin(angle) * radius, cos(angle) * radius) + centre;
		LH3DLine::AddLine(previous, next, colour, NULL);
		previous = next;
	}
}

void DrawSphere(LHPoint& centre, float radius, LH3DColor* colour)
{
	DrawCircleXZ(centre, radius, 0.0f, colour);
	DrawCircleXY(centre, radius, 0.0f, colour);
	DrawCircleYZ(centre, radius, 0.0f, colour);
}
#endif

void InnerRoom::UpdateDoorState(float delta_time)
{
	if (CurrentDoor >= 0)
	{
		if (Temple::DoorPosition < INNER_ROOM_DOOR_OPEN_POSITION)
		{
			bool wasClosed = Temple::DoorPosition <= 0.0f;
			Temple::DoorPosition += Temple::DoorSpeed * delta_time;
			bool isClosed = Temple::DoorPosition <= 0.0f;
			if (wasClosed != isClosed && wasClosed)
			{
				PlayDoorSound(LH_SAMPLE_G_CITADELDOOROPEN_01);
			}
			if (Temple::DoorPosition > INNER_ROOM_DOOR_OPEN_POSITION)
			{
				Temple::DoorPosition = INNER_ROOM_DOOR_OPEN_POSITION;
			}
		}
		else if (Temple::DoorPosition > INNER_ROOM_DOOR_OPEN_POSITION)
		{
			Temple::DoorPosition += Temple::DoorSpeed * delta_time;
			if (Temple::DoorPosition > INNER_ROOM_DOOR_END_POSITION)
			{
				Temple::DoorPosition = 0.0f;
				CurrentDoor = -1;
			}
		}
	}
	else
	{
		Temple::DoorPosition = 0.0f;
	}
	SetDoorMatrices();
}

void InnerRoom::SetDoorMatrices()
{
	float angle = 0.0f;
	if (Temple::DoorPosition > 0.0f && Temple::DoorPosition < INNER_ROOM_DOOR_END_POSITION)
	{
		angle = (float)((1.0 - cos(Temple::DoorPosition * PI_F)) * INNER_ROOM_DOOR_OPEN_ANGLE);
	}
	for (int i = 0; i < INNER_ROOM_NUM_DOOR_MATRICES; i++)
	{
		if (i == CurrentDoor)
		{
			LH3DMesh::g_my_list_matrix[i].SetRotationY(-angle);
		}
		else if (i == CurrentDoor + 1)
		{
			LH3DMesh::g_my_list_matrix[i].SetRotationY(angle);
		}
		else
		{
			LH3DMesh::g_my_list_matrix[i].SetIdentity();
		}
	}
}

void InnerRoom::OpenDoor(int door, float position, float speed)
{
	Temple::DoorSpeed = speed;
	if (Temple::DoorPosition <= INNER_ROOM_DOOR_OPEN_POSITION && CurrentDoor == door)
	{
		return;
	}
	Temple::DoorPosition = position;
	if (door >= 0)
	{
		CurrentDoor = door;
	}
}

void InnerRoom::FastCloseDoor()
{
	if (CurrentDoor >= 0)
	{
		PlayDoorSound(LH_SAMPLE_G_CITADELDOORCLOSE_02);
		Temple::DoorPosition = INNER_ROOM_DOOR_END_POSITION;
		Temple::DoorSpeed = INNER_ROOM_DOOR_FAST_SPEED;
	}
}

void CloseDoor(int door, float speed)
{
	if (door >= 0)
	{
		InnerRoom::CurrentDoor = door;
	}
	if (InnerRoom::CurrentDoor >= 0 && Temple::DoorPosition <= INNER_ROOM_DOOR_OPEN_POSITION)
	{
		PlayDoorSound(LH_SAMPLE_G_CITADELDOORCLOSE_02);
		Temple::DoorSpeed = speed;
		Temple::DoorPosition = INNER_ROOM_DOOR_END_POSITION - Temple::DoorPosition;
		if (Temple::DoorPosition <= INNER_ROOM_DOOR_OPEN_POSITION)
		{
			Temple::DoorPosition += INNER_ROOM_DOOR_REOPEN_MARGIN;
		}
	}
}

InnerRoom::InnerRoom()
{
	Position = LHPoint(0.0f, 0.0f, 0.0f);
	HasFloor = true;
	Radius = INNER_ROOM_DEFAULT_RADIUS;
	Mesh = FloorMesh = NULL;
	Object = FloorObject = NULL;
	Glow = NULL;
	VolLights = NULL;
}

InnerRoom::~InnerRoom()
{
	CloseLights();
	CloseMesh();
}

void InnerRoom::InitLights(char* name)
{
	CloseLights();
	VolLights = NEW(193) VolLightManager;
	VolLights->Init(Object, 1.0f);
	Glow = NEW(195) GlowManager;
	Glow->Load(name);
}

void InnerRoom::CloseLights()
{
	delete Glow;
	delete VolLights;
	Glow = NULL;
	VolLights = NULL;
}

void InnerRoom::InitMesh(const LHPoint& position, char* mesh_name, char* floor_mesh_name)
{
	CloseMesh();
	Mesh = LH3DMesh::CreateFromHD(mesh_name, false);
	Object = LH3DObject::Create(LH3DObject::STATIC);
	Object->SetMesh(Mesh, NULL, NULL);
	Object->SetDynamicLighting(false);
	Object->SetPosition(position, 0.0f, 1.0f);
	if (floor_mesh_name != NULL)
	{
		FloorMesh = LH3DMesh::CreateFromHD(floor_mesh_name, false);
		FloorObject = LH3DObject::Create(LH3DObject::STATIC);
		FloorObject->SetMesh(FloorMesh, NULL, NULL);
		FloorObject->SetDynamicLighting(false);
		FloorObject->SetPosition(position, 0.0f, 1.0f);
	}
}

void InnerRoom::CloseMesh()
{
	if (Mesh != NULL)
	{
		Mesh->Release();
	}
	if (Object != NULL)
	{
		Object->Release();
	}
	if (FloorMesh != NULL)
	{
		FloorMesh->Release();
	}
	if (FloorObject != NULL)
	{
		FloorObject->Release();
	}
	Mesh = FloorMesh = NULL;
	Object = FloorObject = NULL;
}

int InnerRoom::Draw(bool reflection, SubMeshDrawData* sub_mesh_data, int num_sub_meshes)
{
	int result = -1;
	if (FloorObject != NULL && reflection)
	{
		MirrorObject(Object);
		Object->SetNeedClipping(true);
		static_cast<LH3DStaticObject*>(Object)->DrawLightMap(
			sub_mesh_data, num_sub_meshes,
			LH3DLevelOfDetail::g_citadellod.Lightmaps ? LH3D_2ND_TEX_MODE_MODULATE_2X : LH3D_2ND_TEX_MODE_OFF,
			LH3D_2ND_TEX_MODE_MODULATE, true, false);
		Object->SetColorSpecular(Temple::CitadelColour.GetColor(), Temple::CitadelSpecular.GetColor());
		MirrorObject(Object);
	}
	if (!reflection)
	{
		Object->SetNeedClipping(true);
		Object->SetColorSpecular(Temple::CitadelColour.GetColor(), Temple::CitadelSpecular.GetColor());
		result = static_cast<LH3DStaticObject*>(Object)->DrawLightMap(
			sub_mesh_data, num_sub_meshes,
			LH3DLevelOfDetail::g_citadellod.Lightmaps ? LH3D_2ND_TEX_MODE_MODULATE_2X : LH3D_2ND_TEX_MODE_OFF,
			LH3D_2ND_TEX_MODE_MODULATE, false, true);
	}
	return result;
}

void InnerRoom::DrawFloor(int alpha)
{
	if (FloorObject == NULL)
	{
		return;
	}
	FloorObject->SetNeedClipping(true);
	FloorObject->SetColorSpecular((Temple::CitadelColour.GetColor() & LH3D_COLOR_RGB_MASK) + (alpha << 24),
	                              Temple::CitadelSpecular.GetColor());
	FloorObject->SetDrawWithGlobalAlpha(true);
	static_cast<LH3DStaticObject*>(FloorObject)
		->DrawLightMap(
			NULL, 0, LH3DLevelOfDetail::g_citadellod.Lightmaps ? LH3D_2ND_TEX_MODE_MODULATE_2X : LH3D_2ND_TEX_MODE_OFF,
			LH3D_2ND_TEX_MODE_MODULATE, false, false);
}

void InnerRoom::DrawGlow(bool reflection)
{
	if (!LH3DLevelOfDetail::g_citadellod.Glows)
	{
		return;
	}
	if (FloorObject != NULL && reflection)
	{
		MirrorObject(Object);
		Glow->Draw(Object, 1.0f, false);
		MirrorObject(Object);
	}
	if (!reflection && LH3DLevelOfDetail::g_citadellod.VolumeLight)
	{
		Glow->Draw(Object, 1.0f, true);
		VolLights->Draw();
	}
}

void InnerCamera::FocusOnSubMesh(LH3DMesh* mesh, int sub_mesh, float offset_x, float offset_y, float offset_z)
{
	ClickedDoor = sub_mesh;
	if (sub_mesh < 0)
	{
		return;
	}
	SubmeshNameData* names = reinterpret_cast<SubmeshNameData*>(mesh->GetNameData());
	if (names != NULL)
	{
		SubmeshName& name = names->Names[sub_mesh];
		LHPoint      focus = (name.BoxMin + name.BoxMax) * 0.5f;
		LHPoint      offset;
		offset.Set(offset_x, offset_y, offset_z);
		LHPoint position = focus + offset;
		name.Transform.TransformPoint(position);
		name.Transform.TransformPoint(focus);
		ZoomPosition = position;
		ZoomFocus = focus;
		if (State != INNER_CAMERA_STATE_FOCUSED)
		{
			GGlobal::Global.audio->PlaySoundEffect(
				NULL, LH_SAMPLE_G_WOOSH_01 + GetTickCount() % (LH_SAMPLE_G_WOOSH_04 - LH_SAMPLE_G_WOOSH_01 + 1),
				LH_SAMPLE_PLAY_TYPE_RESTART, 0, false, false, AUDIO_SFX_BANK_TYPE_IN_GAME);
		}
	}
}

void InnerCamera::TriggerIntro(bool snap, Zoomer3d* position, Zoomer3d* focus)
{
	State = INNER_CAMERA_STATE_INTRO;
	StateTime = 0.0f;
	IntroTime = 0.0f;
	if (snap)
	{
		BlendFromIntroStart = true;
		IntroStartPosition.SetPosition(LHPoint(LH3DTech::g_camera.pos));
		IntroStartFocus.SetPosition(LHPoint(LH3DTech::g_camera.foc));
		if (position != NULL)
		{
			IntroStartPosition = *position;
			ZoomerPos = *position;
		}
		if (focus != NULL)
		{
			IntroStartFocus = *focus;
			ZoomerFoc = *focus;
		}
	}
}

bool InnerCamera::RayCast(int x, int y, InnerRoom* room, float* distance, float* angle, float* height, bool* on_floor,
                          LHPoint* point)
{
	LHPoint ray;
	LH3DTech::Get3DPointFromScreen(LHCoord(x, y), ray, 0.0f);
	LHPoint origin;
	origin = LHPoint(LH3DTech::GetCameraPosition());
	ray -= room->Position;
	origin -= room->Position;
	ray -= origin;

	bool  hitFloor = false;
	float floorTime;
	if (room->HasFloor && fabs(ray.y) > INNER_CAMERA_FLOOR_EPSILON)
	{
		floorTime = -origin.y / ray.y;
		if (floorTime > 0.0f)
		{
			hitFloor = true;
		}
	}

	bool    hitWall = false;
	float   wallTime;
	LHPoint flatOrigin(origin);
	LHPoint flatRay(ray);
	flatOrigin.y = flatRay.y = 0.0f;
	float a = flatRay * flatRay;
	float b = 2.0f * (flatRay * flatOrigin);
	float c = flatOrigin * flatOrigin - room->Radius * room->Radius;
	float discriminant = b * b - 4.0f * a * c;
	if (discriminant > 0.0f)
	{
		if (c < 0.0f)
		{
			wallTime = (-b + sqrt(discriminant)) / (2.0f * a);
		}
		else
		{
			wallTime = (-b - sqrt(discriminant)) / (2.0f * a);
		}
		if (wallTime > 0.0f)
		{
			hitWall = true;
		}
	}
	if (!hitWall && !hitFloor)
	{
		return false;
	}
	if (hitWall == true && hitFloor == true && wallTime < floorTime)
	{
		hitFloor = false;
	}
	float time;
	if (hitFloor)
	{
		if (on_floor != NULL)
		{
			*on_floor = true;
		}
		time = floorTime;
		HitNormal = LHPoint(0.0f, 1.0f, 0.0f);
	}
	else
	{
		if (on_floor != NULL)
		{
			*on_floor = false;
		}
		time = wallTime;
		HitNormal = ray * -1.0f;
		HitNormal.Normalize();
	}

	LHPoint hit = origin + ray * time;
	if (distance != NULL)
	{
		*distance = sqrt(hit.x * hit.x + hit.z * hit.z);
	}
	if (angle != NULL)
	{
		*angle = atan2(hit.z, hit.x);
	}
	hit += room->Position;
	if (point != NULL)
	{
		*point = hit;
	}
	if (height != NULL)
	{
		*height = hit.y;
	}
	return true;
}

void InnerCamera::UpdateMain(InnerRoom* room, float delta_time, int mouse_message, int right_button,
                             const LHCoord& coord, bool mouse_down)
{
	NextState = State;
	switch (State)
	{
	case INNER_CAMERA_STATE_INTRO: {
		StateTime += delta_time;
		IntroTime += delta_time;
		if (IntroTime > INNER_CAMERA_INTRO_DOOR_DELAY)
		{
			CloseDoor(-1, INNER_CAMERA_INTRO_CLOSE_SPEED);
		}
		lh3dcamera->GetCamera(NULL, StateTime * INNER_CAMERA_MILLISECONDS_PER_SECOND, &current_pos, &CurrentFoc);
		ZoomScale.x = ZoomScale.y = INNER_CAMERA_INTRO_SETTLE_TIME;
#ifdef VERSION_BW1W100
		float duration = lh3dcamera->Duration * 0.001f;
#else
		float duration = lh3dcamera->Duration / INNER_CAMERA_MILLISECONDS_PER_SECOND;
#endif
		if (StateTime > duration + INNER_CAMERA_INTRO_SETTLE_TIME)
		{
			NextState = INNER_CAMERA_STATE_FREE;
		}
		if (mouse_message && !PrevMouseMessage)
		{
			NextState = INNER_CAMERA_STATE_FREE;
			Temple::FadeLevel = 1.0f;
		}
		float blendOut = StateTime - (duration - INNER_CAMERA_INTRO_BLEND_OUT);
		if (blendOut > 0.0f && BlendToIntroEnd)
		{
			LHPoint position, focus;
			position = CameraPosition;
			focus = CameraFocus;
			if (blendOut > 1.0f)
			{
				blendOut = 1.0f;
			}
			current_pos = current_pos + (position - current_pos) * blendOut;
			CurrentFoc = CurrentFoc + (focus - CurrentFoc) * blendOut;
		}
		float blendIn = (INNER_CAMERA_INTRO_BLEND_IN - IntroTime) / INNER_CAMERA_INTRO_BLEND_IN;
		if (blendIn > 0.0f && BlendFromIntroStart)
		{
			IntroStartPosition.Update(delta_time);
			IntroStartFocus.Update(delta_time);
			LHPoint position, focus;
			position = IntroStartPosition.GetCurrentValue();
			focus = IntroStartFocus.GetCurrentValue();
			if (blendIn > 1.0f)
			{
				blendIn = 1.0f;
			}
			current_pos = current_pos + (position - current_pos) * blendIn;
			CurrentFoc = CurrentFoc + (focus - CurrentFoc) * blendIn;
			ZoomScale.x *= 1.0f - blendIn;
			ZoomScale.y *= 1.0f - blendIn;
		}
		break;
	}
	case INNER_CAMERA_STATE_FLY: {
		LHMatrix camera = LH3DTech::g_world_to_camera;
		if (LHSystem::GetKeyboard().IsKeyDown(KB_A))
		{
			MoveVelocity.x += camera._13 * delta_time * INNER_CAMERA_FLY_ACCELERATION;
			MoveVelocity.y += camera._23 * delta_time * INNER_CAMERA_FLY_ACCELERATION;
			MoveVelocity.z += camera._33 * delta_time * INNER_CAMERA_FLY_ACCELERATION;
		}
		if (LHSystem::GetKeyboard().IsKeyDown(KB_Z))
		{
			MoveVelocity.x -= camera._13 * delta_time * INNER_CAMERA_FLY_ACCELERATION;
			MoveVelocity.y -= camera._23 * delta_time * INNER_CAMERA_FLY_ACCELERATION;
			MoveVelocity.z -= camera._33 * delta_time * INNER_CAMERA_FLY_ACCELERATION;
		}
		if (GGame::g_game->control_map->IsActionPerformed(BINDABLE_ACTION_MOVE_LEFT))
		{
			RotationVelocity.x -= delta_time * INNER_CAMERA_TURN_ACCELERATION;
		}
		if (GGame::g_game->control_map->IsActionPerformed(BINDABLE_ACTION_MOVE_RIGHT))
		{
			RotationVelocity.x += delta_time * INNER_CAMERA_TURN_ACCELERATION;
		}
		if (GGame::g_game->control_map->IsActionPerformed(BINDABLE_ACTION_MOVE_FORWARDS))
		{
			RotationVelocity.y += delta_time * INNER_CAMERA_TURN_ACCELERATION;
		}
		if (GGame::g_game->control_map->IsActionPerformed(BINDABLE_ACTION_MOVE_BACKWARDS))
		{
			RotationVelocity.y -= delta_time * INNER_CAMERA_TURN_ACCELERATION;
		}
		MoveVelocity *= exp(-INNER_CAMERA_FLY_DAMPING * delta_time);
		RotationVelocity *= exp(-INNER_CAMERA_FLY_DAMPING * delta_time);
		LHMatrix rotation;
		rotation.SetIdentity();
		rotation.SetYXZMatrixOnly(RotationVelocity.x, RotationVelocity.y, 0.0f);
		camera.PostMultiply(rotation);
		current_pos = ZoomerPos.GetCurrentValue() + MoveVelocity * delta_time;
		CurrentFoc = current_pos + LHPoint(camera._13, camera._23, camera._33) * INNER_CAMERA_FLY_FOCUS_DISTANCE;
		ZoomScale.x = ZoomScale.y = 0.0f;
		break;
	}
	case INNER_CAMERA_STATE_THROUGH_DOOR:
		if (mouse_message && !PrevMouseMessage)
		{
			DoorStage = INNER_CAMERA_DOOR_SKIPPED;
		}
		if (DoorStage == INNER_CAMERA_DOOR_APPROACH && StateTime > INNER_CAMERA_DOOR_APPROACH_TIME)
		{
			current_pos = DoorOffsets[0];
			CurrentFoc = DoorOffsets[1];
			ZoomerPos.SetDestinationWithTime(current_pos, INNER_CAMERA_DOOR_PASSAGE_TIME);
			ZoomerFoc.SetDestinationWithTime(CurrentFoc, INNER_CAMERA_DOOR_PASSAGE_TIME);
			DoorStage = INNER_CAMERA_DOOR_PASSAGE;
		}
		StateTime += delta_time;
		ZoomScale.x = ZoomScale.y = INNER_CAMERA_DOOR_ZOOM_TIME;
		if (StateTime > INNER_CAMERA_DOOR_DURATION)
		{
			DoorStage = INNER_CAMERA_DOOR_FINISHED;
		}
		UpdateDestination = false;
		break;
	default:
		NextState = INNER_CAMERA_STATE_FLY;
		break;
	}
}

void InnerCamera::PreDraw()
{
	LH3DTech::ChangeFov(HALF_PI_F);
	LH3DTech::SetNearClipping(INNER_CAMERA_NEAR_CLIP);
	CurrentFoc = ZoomerFoc.GetCurrentValue();
	current_pos = ZoomerPos.GetCurrentValue();
	LH3DTech::UpdateCamera(current_pos, CurrentFoc);
}

uint32_t InnerCamera::CalcDoorHit(InnerRoom* room, LHCoord coord, float radius, bool wide_door)
{
	LHPoint savedPosition = room->Position;
	float   savedRadius = room->Radius;
	room->Position = LHPoint(0.0f, 0.0f, 0.0f);
	room->Radius = radius;
	int   door = -1;
	float margin = wide_door ? INNER_CAMERA_DOOR_WIDE_MARGIN : INNER_CAMERA_DOOR_NARROW_MARGIN;
	if (State == INNER_CAMERA_STATE_FREE)
	{
		InnerRoom::FastCloseDoor();
	}
	float   hitDistance;
	float   hitAngle;
	float   hitHeight;
	bool    onFloor;
	LHPoint hitPoint;
	if (RayCast(coord.x, coord.y, room, &hitDistance, &hitAngle, &hitHeight, &onFloor, &hitPoint) &&
	    hitDistance > INNER_CAMERA_HIT_NEAR_DISTANCE && !onFloor && hitHeight > INNER_CAMERA_DOOR_MIN_HEIGHT &&
	    hitHeight < INNER_CAMERA_DOOR_MAX_HEIGHT)
	{
		float slotAngle = hitAngle + INNER_CAMERA_DOOR_ANGLE_OFFSET;
		for (door = 0; slotAngle > INNER_CAMERA_DOOR_SLOT_ANGLE; door++)
		{
			slotAngle -= INNER_CAMERA_DOOR_SLOT_ANGLE;
		}
		if (slotAngle < INNER_CAMERA_DOOR_CENTRE - margin && slotAngle > margin)
		{
			door &= INNER_CAMERA_DOOR_SLOTS - 1;
		}
		else
		{
			door = -1;
		}
	}
	room->Position = savedPosition;
	room->Radius = savedRadius;
	return door;
}

void InnerCamera::Init(char* file_name)
{
	ClickedDoor = -1;
	ZoomProgress = 0.0f;
	BlendToIntroEnd = false;
	BlendFromIntroStart = false;
	RotationVelocity = MoveVelocity = LHPoint(0.0f, 0.0f, 0.0f);
	StateTime = 0.0f;
	IntroTime = 0.0f;
	HighlightedDoor = -1;
	ZoomerPos.SetPosition(LHPoint(LH3DTech::GetCameraPosition()));
	ZoomerFoc.SetPosition(LHPoint(LH3DTech::GetCameraTarget()));
	State = INNER_CAMERA_STATE_FREE;
	PrevMouseMessage = 0;
	if (file_name != NULL)
	{
		strcpy(filename, file_name);
		ReloadCamera(file_name);
		State = INNER_CAMERA_STATE_INTRO;
		LHPoint position, focus;
		lh3dcamera->GetCamera(NULL, StateTime * INNER_CAMERA_MILLISECONDS_PER_SECOND, &position, &focus);
		ZoomerPos.SetPosition(position);
		ZoomerFoc.SetPosition(focus);
	}
}

void InnerCamera::ReloadCamera(char* file_name)
{
	if (file_name == NULL)
	{
		file_name = filename;
	}
	if (*file_name == '\0')
	{
		return;
	}
	if (lh3dcamera != NULL)
	{
		lh3dcamera->Release();
	}
	lh3dcamera = NULL;
	uint32_t length;
	LHFileLength(file_name, &length);
	void* data = LH3DMem::Alloc(length);
	LHLoadData(file_name, data, length, NULL);
	lh3dcamera = LH3DCamera::Create(data);
	LH3DMem::Free(data);
}

void InnerCamera::Close()
{
	if (lh3dcamera != NULL)
	{
		lh3dcamera->Release();
	}
	lh3dcamera = NULL;
}

InnerCamera::~InnerCamera()
{
	Close();
}

InnerCamera::InnerCamera()
{
	lh3dcamera = NULL;
	filename[0] = '\0';
}

void MiniMap::Close()
{
	Material->Release();
	Texture->Release();
}

void MiniMap::Init()
{
	memset(Cells, 0, sizeof(Cells));
	TextureFormat format;
	Texture = LH3DTexture::Create(NULL, LH3D_TEXTURE_TYPE_SYSTEM_MEMORY | LH3D_TEXTURE_FLAGS_ALPHA,
	                              LH3D_TEXTURE_ID_NONE, &format);
	Material = LH3DRender::CreateMaterial(LH3DMaterial::LH3D_MATERIAL_RENDER_MODE_ALPHA_TEXTURED_ALPHA, Texture);
	Material->Flags &= ~LH3DMaterial::FLAG_DOUBLE_SIDED;
	Material->Flags &= ~LH3DMaterial::FLAG_NEED_TILLING;
	PlayerColourFade = InfluenceFade = MINI_MAP_FULL_VISIBILITY;
}

LHPoint MiniMap::CalcPoint(float x, float z, float* map_height)
{
	x *= MINI_MAP_CELLS_PER_METRE;
	z *= MINI_MAP_CELLS_PER_METRE;
	LHPoint position;
	position.x = x * Scale - OffsetX * Scale;
	position.z = z * Scale - OffsetZ * Scale;
	int     cellX = (int)x;
	int     cellZ = (int)z;
	float   dx = x - cellX;
	float   dz = z - cellZ;
	uint8_t h00 = GetHeight(cellX, cellZ);
	uint8_t h10 = GetHeight(cellX + 1, cellZ);
	uint8_t h01 = GetHeight(cellX, cellZ + 1);
	uint8_t h11 = GetHeight(cellX + 1, cellZ + 1);
	float   nearHeight = h00 + (h10 - h00) * dx;
	float   farHeight = h01 + (h11 - h01) * dx;
	float   height = nearHeight + (farHeight - nearHeight) * dz;
	if (map_height != NULL)
	{
		*map_height = height;
	}
	position.y = height * (LH3DIsland::g_height_unit * Scale * MINI_MAP_CELLS_PER_METRE);
	return position;
}

void MiniMap::CalcPoint(LHPoint& point, float* land_x, float* land_z)
{
	float z = (OffsetZ * Scale + point.z) / Scale * MINI_MAP_METRES_PER_CELL;
	if (land_x != NULL)
	{
		*land_x = (OffsetX * Scale + point.x) / Scale * MINI_MAP_METRES_PER_CELL;
	}
	if (land_z != NULL)
	{
		*land_z = z;
	}
}

void MiniMap::DrawMap()
{
	// BW1W120 0099ee50 BW1M119 0169a868
	static const unsigned long shoreAlpha[] = {0x00000000, 0x55000000, 0xaa000000, 0xff000000};
	LH3DTech::g_current_matrix = &LH3DTech::g_world_to_clipping;
	LH3DRender::SetMaterial(Material, 0);
	PlayerColourFade = InfluenceFade = MINI_MAP_FULL_VISIBILITY;
	float visibility = 1.0f - LH3DPrimitive::GetFogFactor(LHPoint(0.0f, 0.0f, 0.0f));
	PlayerColourFade *= visibility;
	InfluenceFade *= visibility;

	int z;
	for (int base = 0; base < MINI_MAP_SIZE; base += MINI_MAP_STRIP_ROWS)
	{
		Vertex3D*      vertex = LH3DTech::GetCachePoints();
		unsigned long* flags = LH3DTech::GetCacheFlags();
		LHPoint        position;
		float          v = (float)base / MINI_MAP_SIZE;
		position.z = base * Scale - OffsetZ * Scale;
		for (z = base; z <= base + MINI_MAP_STRIP_ROWS; z++)
		{
			position.x = -(OffsetX * Scale);
			float u = 0.0f;
			for (int x = 0; x <= MINI_MAP_SIZE; x++)
			{
				int        index = LH3DIsland::GetIndex(x >> 1, z >> 1);
				LandBlock* block = index != 0 ? LH3DIsland::g_ptr_blocks[index] : NULL;
				if (block != NULL)
				{
					LandCell& cell =
						block->Cells[(x & 1) * (LAND_MESH_LOD_0_CELLS / 2)][(z & 1) * (LAND_MESH_LOD_0_CELLS / 2)];
					int height = cell.altitude;
					Cells[z][x].Height = height;
					position.y = height * (LH3DIsland::g_height_unit * Scale * MINI_MAP_CELLS_PER_METRE);
					vertex->specular = Cells[z][x].Influence;
					vertex->color = Cells[z][x].Player;
					vertex->color = LH3D_BLEND_COLOR(LH3D_COLOR_WHITE, vertex->color, PlayerColourFade);
					vertex->color = LH3D_SCALE_COLOR(vertex->color, cell.darkness);
					int influence = cell.darkness * InfluenceFade >> 8;
					vertex->specular = LH3D_SCALE_COLOR(vertex->specular, influence);
					if (height < (int)ARRAY_SIZE(shoreAlpha))
					{
						vertex->color = (vertex->color & LH3D_COLOR_RGB_MASK) + shoreAlpha[height];
					}
				}
				else
				{
					position.y = 0.0f;
					vertex->color = 0;
					vertex->specular = 0;
				}
				vertex->uv.Set(u, v);
				TransformToClipping(vertex, &position, LH3DTech::g_current_matrix);
				position.x += Scale;
				u += 1.0f / MINI_MAP_SIZE;
				SetClipFlags(flags, vertex);
				if (*flags == LH3DTech::CLIP_CODE_NONE)
				{
					vertex->rhw = 1.0f / vertex->rhw;
					vertex->x = (vertex->rhw * vertex->x + 1.0f) * LH3DTech::g_info_transform.HalfRes.x;
					CLAMP(vertex->x, 0.0f, LH3DTech::g_max_screen[0]);
					vertex->y = LH3DTech::g_info_transform.HalfRes.y -
					            vertex->rhw * vertex->y * LH3DTech::g_info_transform.HalfRes.y;
					CLAMP(vertex->y, 0.0f, LH3DTech::g_max_screen[1]);
					vertex->rhw = LH3DTech::g_info_transform.NearClip * vertex->rhw;
					vertex->z = 1.0f - vertex->rhw;
				}
				flags++;
				vertex++;
			}
			position.z += Scale;
			v += 1.0f / MINI_MAP_SIZE;
		}
		LH3DTech::g_index_count = 0;
		LH3DTech::g_points_count = (MINI_MAP_STRIP_ROWS + 1) * (MINI_MAP_SIZE + 1);
		LH3DTech::g_clip_with_double_sided = false;
		for (z = 0; z < MINI_MAP_STRIP_ROWS; z++)
		{
			for (int col = 0; col < MINI_MAP_SIZE; col++)
			{
				int index = LH3DIsland::GetIndex(col >> 1, (z + base) >> 1);
				if (index == 0 || LH3DIsland::g_ptr_blocks[index] == NULL)
				{
					continue;
				}
				for (int triangle = 0; triangle < 2; triangle++)
				{
					int a, b, c;
					if (triangle)
					{
						a = z * (MINI_MAP_SIZE + 1) + col;
						c = a + 1;
						b = a + MINI_MAP_SIZE + 2;
					}
					else
					{
						a = (z + 1) * (MINI_MAP_SIZE + 1) + col + 1;
						c = a - 1;
						b = c - (MINI_MAP_SIZE + 1);
					}
					unsigned long* clip = LH3DTech::GetCacheFlags();
					if (clip[a] | clip[c] | clip[b])
					{
						if (!(clip[a] & clip[c] & clip[b]))
						{
							LH3DTech::ClipTriangle(a, b, c, LH3DTech::CLIP_CODE_NEAR);
						}
					}
					else
					{
						Vertex3D* points = LH3DTech::GetCachePoints();
						float     abX = points[b].x - points[a].x;
						float     abY = points[b].y - points[a].y;
						float     acX = points[c].x - points[a].x;
						float     acY = points[c].y - points[a].y;
						if (abX * acY - abY * acX > 0.0f)
						{
							LH3DTech::g_list_indices[LH3DTech::g_index_count++] = a;
							LH3DTech::g_list_indices[LH3DTech::g_index_count++] = b;
							LH3DTech::g_list_indices[LH3DTech::g_index_count++] = c;
						}
					}
				}
			}
		}
		if (LH3DTech::g_index_count)
		{
			LH3DRender::g_draw_triangle_func(LH3DTech::g_cache_t_points, LH3DTech::g_points_count,
			                                 LH3DTech::g_list_indices, LH3DTech::g_index_count);
		}
	}
}

void MiniMap::BuildMapTex()
{
	LH3DSurfDesc map;
	Texture->Lock(&map);
	int       pitch = map.Pitch / (int)sizeof(uint16_t);
	int       tileSize = map.Width / LAND_BLOCKS_SIDE;
	int       minX = LOW_RES_TEXTURE_SIZE;
	int       minZ = LOW_RES_TEXTURE_SIZE;
	int       maxX = 0;
	int       maxZ = 0;
	uint16_t* row = static_cast<uint16_t*>(map.Surface);
	for (int z = 0; z < LAND_BLOCKS_SIDE; z++)
	{
		uint16_t* tileRow = row + z * tileSize * pitch;
		for (int x = 0; x < LAND_BLOCKS_SIDE; x++)
		{
			uint16_t*  tile = tileRow + x * tileSize;
			int        index = LH3DIsland::GetIndex(x, z);
			LandBlock* block = index != 0 ? LH3DIsland::g_ptr_blocks[index] : NULL;
			bool32_t   copied = false;
			if (block != NULL)
			{
				minX = min(x, minX);
				maxX = max(x, maxX);
				minZ = min(z, minZ);
				maxZ = max(z, maxZ);
				LH3DTexture* texture = block->LowRes != NULL ? block->LowRes->Texture : NULL;
				if (texture != NULL)
				{
					LH3DSurfDesc source;
					texture->Lock(&source);
					int u = block->LowResPixelU * source.Width / LOW_RES_TEXTURE_SIZE;
					int v = block->LowResPixelV * source.Height / LOW_RES_TEXTURE_SIZE;
					int bits = source.Width == LOW_RES_TEXTURE_SIZE ? 8 : 7;
					if (source.Surface != NULL)
					{
						int       stepU = source.Width / (tileSize * LOW_RES_TEXTURE_TILES_SIDE);
						int       stepV = source.Height / (tileSize * LOW_RES_TEXTURE_TILES_SIDE);
						uint16_t* src = static_cast<uint16_t*>(source.Surface) + ((u * source.Width) >> bits) +
						                ((v * source.Height) >> bits) * source.Width;
						copied = true;
						for (int j = 0; j < tileSize; j++)
						{
							for (int i = 0; i < tileSize; i++)
							{
								tile[j * pitch + i] = src[j * stepV + i * stepU * source.Width];
							}
						}
					}
					else
					{
						for (int j = 0; j < tileSize; j++)
						{
							for (int i = 0; i < tileSize; i++)
							{
								tile[j * pitch + i] = MINI_MAP_MISSING_TEXTURE_COLOUR;
							}
						}
					}
					texture->Unlock();
				}
			}
			if (!copied)
			{
				for (int j = 0; j < tileSize; j++)
				{
					for (int i = 0; i < tileSize; i++)
					{
						tile[j * pitch + i] = 0;
					}
				}
			}
		}
	}
	int width = maxX - minX;
	int height = maxZ - minZ;
	Scale = MINI_MAP_RADIUS / (float)sqrt(width * width + height * height);
	OffsetX = maxX + minX + 1;
	OffsetZ = maxZ + minZ + 1;
	Texture->Unlock();
	if (Texture->GetType() == LH3D_TEXTURE_TYPE_NAMED || Texture->GetType() == LH3D_TEXTURE_TYPE_SYSTEM_MEMORY)
	{
		Texture->ReloadPending = true;
	}
}
