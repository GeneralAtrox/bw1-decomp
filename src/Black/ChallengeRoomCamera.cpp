#include "ChallengeRoomCamera.h"

#include <math.h>

#include <Lionhead/LH3DLib/development/LH3DCamera.h>
#include <Lionhead/LH3DLib/development/LH3DMath.h>

#include "ChallengeRoom.h"
#include "ColourConstants.h"
#include "ControlMap.h"
#include "Game.h"
#include "HelpText.h"
#include "Script.h"
#include "Temple.h"
#include "UniverseRoom.h"
#include "alexmfc.h"

bool32_t (*ChallengeRoom::ControlSetCallbacks[CHALLENGE_ROOM_CONTROL_COUNT])(CallbackData& data) = {
	ChallengeRoom::ChallengePicture1Set,        //
	ChallengeRoom::ChallengePicture2Set,        //
	ChallengeRoom::ChallengePicture3Set,        //
	ChallengeRoom::ChallengePicture4Set,        //
	ChallengeRoom::ChallengePicture5Set,        //
	ChallengeRoom::ChallengePicture6Set,        //
	ChallengeRoom::ChallengePicture7Set,        //
	ChallengeRoom::ChallengePicture8Set,        //
	ChallengeRoom::ChallengePicture9Set,        //
	ChallengeRoom::ChallengePicture10Set,       //
	ChallengeRoom::ChallengePicture11Set,       //
	ChallengeRoom::ChallengePicture12Set,       //
	ChallengeRoom::ChallengePicture13Set,       //
	ChallengeRoom::ChallengePicture14Set,       //
	ChallengeRoom::ChallengePicture15Set,       //
	ChallengeRoom::ChallengePicture16Set,       //
	ChallengeRoom::ChallengePicture17Set,       //
	ChallengeRoom::ChallengePicture18Set,       //
	ChallengeRoom::ChallengePicture19Set,       //
	ChallengeRoom::ChallengePicture20Set,       //
	ChallengeRoom::ChallengePicture21Set,       //
	ChallengeRoom::ChallengeFrame1Set,          //
	ChallengeRoom::ChallengeFrame2Set,          //
	ChallengeRoom::ChallengeFrame3Set,          //
	ChallengeRoom::ChallengeFrame4Set,          //
	ChallengeRoom::ChallengeFrame5Set,          //
	ChallengeRoom::ChallengeFrame6Set,          //
	ChallengeRoom::ChallengeFrame7Set,          //
	ChallengeRoom::ChallengeFrame8Set,          //
	ChallengeRoom::ChallengeFrame9Set,          //
	ChallengeRoom::ChallengeFrame10Set,         //
	ChallengeRoom::ChallengeFrame11Set,         //
	ChallengeRoom::ChallengeFrame12Set,         //
	ChallengeRoom::ChallengeFrame13Set,         //
	ChallengeRoom::ChallengeFrame14Set,         //
	ChallengeRoom::ChallengeFrame15Set,         //
	ChallengeRoom::ChallengeFrame16Set,         //
	ChallengeRoom::ChallengeFrame17Set,         //
	ChallengeRoom::ChallengeFrame18Set,         //
	ChallengeRoom::ChallengeFrame19Set,         //
	ChallengeRoom::ChallengeFrame20Set,         //
	ChallengeRoom::ChallengeFrame21Set,         //
	ChallengeRoom::ChallengeFrameSilver1Set,    //
	ChallengeRoom::ChallengeFrameSilver2Set,    //
	ChallengeRoom::ChallengeFrameSilver3Set,    //
	ChallengeRoom::ChallengeFrameSilver4Set,    //
	ChallengeRoom::ChallengeFrameSilver5Set,    //
	ChallengeRoom::ChallengeFrameSilver6Set,    //
	ChallengeRoom::ChallengeFrameSilver7Set,    //
	ChallengeRoom::ChallengeFrameSilver8Set,    //
	ChallengeRoom::ChallengeFrameSilver9Set,    //
	ChallengeRoom::ChallengeFrameSilver10Set,   //
	ChallengeRoom::ChallengeFrameSilver11Set,   //
	ChallengeRoom::ChallengeFrameSilver12Set,   //
	ChallengeRoom::ChallengeFrameSilver13Set,   //
	ChallengeRoom::ChallengeFrameSilver14Set,   //
	ChallengeRoom::ChallengeFrameSilver15Set,   //
	ChallengeRoom::ChallengeFrameSilver16Set,   //
	ChallengeRoom::ChallengeFrameSilver17Set,   //
	ChallengeRoom::ChallengeFrameSilver18Set,   //
	ChallengeRoom::ChallengeFrameSilver19Set,   //
	ChallengeRoom::ChallengeFrameSilver20Set,   //
	ChallengeRoom::ChallengeFrameSilver21Set,   //
	ChallengeRoom::ChallengeFrameGold1Set,      //
	ChallengeRoom::ChallengeFrameGold2Set,      //
	ChallengeRoom::ChallengeFrameGold3Set,      //
	ChallengeRoom::ChallengeFrameGold4Set,      //
	ChallengeRoom::ChallengeFrameGold5Set,      //
	ChallengeRoom::ChallengeFrameGold6Set,      //
	ChallengeRoom::ChallengeFrameGold7Set,      //
	ChallengeRoom::ChallengeFrameGold8Set,      //
	ChallengeRoom::ChallengeFrameGold9Set,      //
	ChallengeRoom::ChallengeFrameGold10Set,     //
	ChallengeRoom::ChallengeFrameGold11Set,     //
	ChallengeRoom::ChallengeFrameGold12Set,     //
	ChallengeRoom::ChallengeFrameGold13Set,     //
	ChallengeRoom::ChallengeFrameGold14Set,     //
	ChallengeRoom::ChallengeFrameGold15Set,     //
	ChallengeRoom::ChallengeFrameGold16Set,     //
	ChallengeRoom::ChallengeFrameGold17Set,     //
	ChallengeRoom::ChallengeFrameGold18Set,     //
	ChallengeRoom::ChallengeFrameGold19Set,     //
	ChallengeRoom::ChallengeFrameGold20Set,     //
	ChallengeRoom::ChallengeFrameGold21Set,     //
	ChallengeRoom::ChallengePictureButton1Set,  //
	ChallengeRoom::ChallengePictureButton2Set,  //
	ChallengeRoom::ChallengePictureButton3Set,  //
	ChallengeRoom::ChallengePictureButton4Set,  //
	ChallengeRoom::ChallengePictureButton5Set,  //
	ChallengeRoom::ChallengePictureButton6Set,  //
	ChallengeRoom::ChallengePictureButton7Set,  //
	ChallengeRoom::ChallengePictureButton8Set,  //
	ChallengeRoom::ChallengePictureButton9Set,  //
	ChallengeRoom::ChallengePictureButton10Set, //
	ChallengeRoom::ChallengePictureButton11Set, //
	ChallengeRoom::ChallengePictureButton12Set, //
	ChallengeRoom::ChallengePictureButton13Set, //
	ChallengeRoom::ChallengePictureButton14Set, //
	ChallengeRoom::ChallengePictureButton15Set, //
	ChallengeRoom::ChallengePictureButton16Set, //
	ChallengeRoom::ChallengePictureButton17Set, //
	ChallengeRoom::ChallengePictureButton18Set, //
	ChallengeRoom::ChallengePictureButton19Set, //
	ChallengeRoom::ChallengePictureButton20Set, //
	ChallengeRoom::ChallengePictureButton21Set, //
	ChallengeRoom::ChallengeScrollSet,          //
};

bool32_t (*ChallengeRoom::ControlGetCallbacks[CHALLENGE_ROOM_CONTROL_COUNT])(CallbackData& data) = {
	ChallengeRoom::ChallengePicture1Get,        //
	ChallengeRoom::ChallengePicture2Get,        //
	ChallengeRoom::ChallengePicture3Get,        //
	ChallengeRoom::ChallengePicture4Get,        //
	ChallengeRoom::ChallengePicture5Get,        //
	ChallengeRoom::ChallengePicture6Get,        //
	ChallengeRoom::ChallengePicture7Get,        //
	ChallengeRoom::ChallengePicture8Get,        //
	ChallengeRoom::ChallengePicture9Get,        //
	ChallengeRoom::ChallengePicture10Get,       //
	ChallengeRoom::ChallengePicture11Get,       //
	ChallengeRoom::ChallengePicture12Get,       //
	ChallengeRoom::ChallengePicture13Get,       //
	ChallengeRoom::ChallengePicture14Get,       //
	ChallengeRoom::ChallengePicture15Get,       //
	ChallengeRoom::ChallengePicture16Get,       //
	ChallengeRoom::ChallengePicture17Get,       //
	ChallengeRoom::ChallengePicture18Get,       //
	ChallengeRoom::ChallengePicture19Get,       //
	ChallengeRoom::ChallengePicture20Get,       //
	ChallengeRoom::ChallengePicture21Get,       //
	ChallengeRoom::ChallengeFrame1Get,          //
	ChallengeRoom::ChallengeFrame2Get,          //
	ChallengeRoom::ChallengeFrame3Get,          //
	ChallengeRoom::ChallengeFrame4Get,          //
	ChallengeRoom::ChallengeFrame5Get,          //
	ChallengeRoom::ChallengeFrame6Get,          //
	ChallengeRoom::ChallengeFrame7Get,          //
	ChallengeRoom::ChallengeFrame8Get,          //
	ChallengeRoom::ChallengeFrame9Get,          //
	ChallengeRoom::ChallengeFrame10Get,         //
	ChallengeRoom::ChallengeFrame11Get,         //
	ChallengeRoom::ChallengeFrame12Get,         //
	ChallengeRoom::ChallengeFrame13Get,         //
	ChallengeRoom::ChallengeFrame14Get,         //
	ChallengeRoom::ChallengeFrame15Get,         //
	ChallengeRoom::ChallengeFrame16Get,         //
	ChallengeRoom::ChallengeFrame17Get,         //
	ChallengeRoom::ChallengeFrame18Get,         //
	ChallengeRoom::ChallengeFrame19Get,         //
	ChallengeRoom::ChallengeFrame20Get,         //
	ChallengeRoom::ChallengeFrame21Get,         //
	ChallengeRoom::ChallengeFrameSilver1Get,    //
	ChallengeRoom::ChallengeFrameSilver2Get,    //
	ChallengeRoom::ChallengeFrameSilver3Get,    //
	ChallengeRoom::ChallengeFrameSilver4Get,    //
	ChallengeRoom::ChallengeFrameSilver5Get,    //
	ChallengeRoom::ChallengeFrameSilver6Get,    //
	ChallengeRoom::ChallengeFrameSilver7Get,    //
	ChallengeRoom::ChallengeFrameSilver8Get,    //
	ChallengeRoom::ChallengeFrameSilver9Get,    //
	ChallengeRoom::ChallengeFrameSilver10Get,   //
	ChallengeRoom::ChallengeFrameSilver11Get,   //
	ChallengeRoom::ChallengeFrameSilver12Get,   //
	ChallengeRoom::ChallengeFrameSilver13Get,   //
	ChallengeRoom::ChallengeFrameSilver14Get,   //
	ChallengeRoom::ChallengeFrameSilver15Get,   //
	ChallengeRoom::ChallengeFrameSilver16Get,   //
	ChallengeRoom::ChallengeFrameSilver17Get,   //
	ChallengeRoom::ChallengeFrameSilver18Get,   //
	ChallengeRoom::ChallengeFrameSilver19Get,   //
	ChallengeRoom::ChallengeFrameSilver20Get,   //
	ChallengeRoom::ChallengeFrameSilver21Get,   //
	ChallengeRoom::ChallengeFrameGold1Get,      //
	ChallengeRoom::ChallengeFrameGold2Get,      //
	ChallengeRoom::ChallengeFrameGold3Get,      //
	ChallengeRoom::ChallengeFrameGold4Get,      //
	ChallengeRoom::ChallengeFrameGold5Get,      //
	ChallengeRoom::ChallengeFrameGold6Get,      //
	ChallengeRoom::ChallengeFrameGold7Get,      //
	ChallengeRoom::ChallengeFrameGold8Get,      //
	ChallengeRoom::ChallengeFrameGold9Get,      //
	ChallengeRoom::ChallengeFrameGold10Get,     //
	ChallengeRoom::ChallengeFrameGold11Get,     //
	ChallengeRoom::ChallengeFrameGold12Get,     //
	ChallengeRoom::ChallengeFrameGold13Get,     //
	ChallengeRoom::ChallengeFrameGold14Get,     //
	ChallengeRoom::ChallengeFrameGold15Get,     //
	ChallengeRoom::ChallengeFrameGold16Get,     //
	ChallengeRoom::ChallengeFrameGold17Get,     //
	ChallengeRoom::ChallengeFrameGold18Get,     //
	ChallengeRoom::ChallengeFrameGold19Get,     //
	ChallengeRoom::ChallengeFrameGold20Get,     //
	ChallengeRoom::ChallengeFrameGold21Get,     //
	ChallengeRoom::ChallengePictureButton1Get,  //
	ChallengeRoom::ChallengePictureButton2Get,  //
	ChallengeRoom::ChallengePictureButton3Get,  //
	ChallengeRoom::ChallengePictureButton4Get,  //
	ChallengeRoom::ChallengePictureButton5Get,  //
	ChallengeRoom::ChallengePictureButton6Get,  //
	ChallengeRoom::ChallengePictureButton7Get,  //
	ChallengeRoom::ChallengePictureButton8Get,  //
	ChallengeRoom::ChallengePictureButton9Get,  //
	ChallengeRoom::ChallengePictureButton10Get, //
	ChallengeRoom::ChallengePictureButton11Get, //
	ChallengeRoom::ChallengePictureButton12Get, //
	ChallengeRoom::ChallengePictureButton13Get, //
	ChallengeRoom::ChallengePictureButton14Get, //
	ChallengeRoom::ChallengePictureButton15Get, //
	ChallengeRoom::ChallengePictureButton16Get, //
	ChallengeRoom::ChallengePictureButton17Get, //
	ChallengeRoom::ChallengePictureButton18Get, //
	ChallengeRoom::ChallengePictureButton19Get, //
	ChallengeRoom::ChallengePictureButton20Get, //
	ChallengeRoom::ChallengePictureButton21Get, //
	ChallengeRoom::ChallengeScrollGet,          //
};

ControlDescriptionData ChallengeRoom::Controls[CHALLENGE_ROOM_CONTROL_COUNT] = {
	{"LH_Picture_Challenge_01"},      //
	{"LH_Picture_Challenge_02"},      //
	{"LH_Picture_Challenge_03"},      //
	{"LH_Picture_Challenge_04"},      //
	{"LH_Picture_Challenge_05"},      //
	{"LH_Picture_Challenge_06"},      //
	{"LH_Picture_Challenge_07"},      //
	{"LH_Picture_Challenge_08"},      //
	{"LH_Picture_Challenge_09"},      //
	{"LH_Picture_Challenge_10"},      //
	{"LH_Picture_Challenge_11"},      //
	{"LH_Picture_Challenge_12"},      //
	{"LH_Picture_Challenge_13"},      //
	{"LH_Picture_Challenge_14"},      //
	{"LH_Picture_Challenge_15"},      //
	{"LH_Picture_Challenge_16"},      //
	{"LH_Picture_Challenge_17"},      //
	{"LH_Picture_Challenge_18"},      //
	{"LH_Picture_Challenge_19"},      //
	{"LH_Picture_Challenge_20"},      //
	{"LH_Picture_Challenge_21"},      //
	{"LH_FRAME_CHALLENGE_01"},        //
	{"LH_FRAME_CHALLENGE_02"},        //
	{"LH_FRAME_CHALLENGE_03"},        //
	{"LH_FRAME_CHALLENGE_04"},        //
	{"LH_FRAME_CHALLENGE_05"},        //
	{"LH_FRAME_CHALLENGE_06"},        //
	{"LH_FRAME_CHALLENGE_07"},        //
	{"LH_FRAME_CHALLENGE_08"},        //
	{"LH_FRAME_CHALLENGE_09"},        //
	{"LH_FRAME_CHALLENGE_10"},        //
	{"LH_FRAME_CHALLENGE_11"},        //
	{"LH_FRAME_CHALLENGE_12"},        //
	{"LH_FRAME_CHALLENGE_13"},        //
	{"LH_FRAME_CHALLENGE_14"},        //
	{"LH_FRAME_CHALLENGE_15"},        //
	{"LH_FRAME_CHALLENGE_16"},        //
	{"LH_FRAME_CHALLENGE_17"},        //
	{"LH_FRAME_CHALLENGE_18"},        //
	{"LH_FRAME_CHALLENGE_19"},        //
	{"LH_FRAME_CHALLENGE_20"},        //
	{"LH_FRAME_CHALLENGE_21"},        //
	{"LH_FRAME_CHALLENGE_SILVER_01"}, //
	{"LH_FRAME_CHALLENGE_SILVER_02"}, //
	{"LH_FRAME_CHALLENGE_SILVER_03"}, //
	{"LH_FRAME_CHALLENGE_SILVER_04"}, //
	{"LH_FRAME_CHALLENGE_SILVER_05"}, //
	{"LH_FRAME_CHALLENGE_SILVER_06"}, //
	{"LH_FRAME_CHALLENGE_SILVER_07"}, //
	{"LH_FRAME_CHALLENGE_SILVER_08"}, //
	{"LH_FRAME_CHALLENGE_SILVER_09"}, //
	{"LH_FRAME_CHALLENGE_SILVER_10"}, //
	{"LH_FRAME_CHALLENGE_SILVER_11"}, //
	{"LH_FRAME_CHALLENGE_SILVER_12"}, //
	{"LH_FRAME_CHALLENGE_SILVER_13"}, //
	{"LH_FRAME_CHALLENGE_SILVER_14"}, //
	{"LH_FRAME_CHALLENGE_SILVER_15"}, //
	{"LH_FRAME_CHALLENGE_SILVER_16"}, //
	{"LH_FRAME_CHALLENGE_SILVER_17"}, //
	{"LH_FRAME_CHALLENGE_SILVER_18"}, //
	{"LH_FRAME_CHALLENGE_SILVER_19"}, //
	{"LH_FRAME_CHALLENGE_SILVER_20"}, //
	{"LH_FRAME_CHALLENGE_SILVER_21"}, //
	{"LH_FRAME_CHALLENGE_GOLD_01"},   //
	{"LH_FRAME_CHALLENGE_GOLD_02"},   //
	{"LH_FRAME_CHALLENGE_GOLD_03"},   //
	{"LH_FRAME_CHALLENGE_GOLD_04"},   //
	{"LH_FRAME_CHALLENGE_GOLD_05"},   //
	{"LH_FRAME_CHALLENGE_GOLD_06"},   //
	{"LH_FRAME_CHALLENGE_GOLD_07"},   //
	{"LH_FRAME_CHALLENGE_GOLD_08"},   //
	{"LH_FRAME_CHALLENGE_GOLD_09"},   //
	{"LH_FRAME_CHALLENGE_GOLD_10"},   //
	{"LH_FRAME_CHALLENGE_GOLD_11"},   //
	{"LH_FRAME_CHALLENGE_GOLD_12"},   //
	{"LH_FRAME_CHALLENGE_GOLD_13"},   //
	{"LH_FRAME_CHALLENGE_GOLD_14"},   //
	{"LH_FRAME_CHALLENGE_GOLD_15"},   //
	{"LH_FRAME_CHALLENGE_GOLD_16"},   //
	{"LH_FRAME_CHALLENGE_GOLD_17"},   //
	{"LH_FRAME_CHALLENGE_GOLD_18"},   //
	{"LH_FRAME_CHALLENGE_GOLD_19"},   //
	{"LH_FRAME_CHALLENGE_GOLD_20"},   //
	{"LH_FRAME_CHALLENGE_GOLD_21"},   //
	{"LH_Button_Challenge_01"},       //
	{"LH_Button_Challenge_02"},       //
	{"LH_Button_Challenge_03"},       //
	{"LH_Button_Challenge_04"},       //
	{"LH_Button_Challenge_05"},       //
	{"LH_Button_Challenge_06"},       //
	{"LH_Button_Challenge_07"},       //
	{"LH_Button_Challenge_08"},       //
	{"LH_Button_Challenge_09"},       //
	{"LH_Button_Challenge_10"},       //
	{"LH_Button_Challenge_11"},       //
	{"LH_Button_Challenge_12"},       //
	{"LH_Button_Challenge_13"},       //
	{"LH_Button_Challenge_14"},       //
	{"LH_Button_Challenge_15"},       //
	{"LH_Button_Challenge_16"},       //
	{"LH_Button_Challenge_17"},       //
	{"LH_Button_Challenge_18"},       //
	{"LH_Button_Challenge_19"},       //
	{"LH_Button_Challenge_20"},       //
	{"LH_Button_Challenge_21"},       //
	{"LH_Scroll_Challenge"},          //
};

void ChallengeRoomCamera::Reinit()
{
	InnerCamera::Reinit();
	LHPoint position;
	LHPoint focus;
	lh3dcamera->GetCamera(NULL, lh3dcamera->Duration, &position, &focus);
	EndPosition = position;
	LHPoint direction = focus - position;
	Heading = atan360(direction.x, direction.z) + HALF_PI_F;
	Pitch = CHALLENGE_ROOM_CAMERA_DEFAULT_PITCH;
	Height = CHALLENGE_ROOM_CAMERA_DEFAULT_HEIGHT;
	FocusExited = false;
}

void ChallengeRoomCamera::Init(char* file_name)
{
	FocusExited = false;
	InnerCamera::Init(file_name);
	FocusedSubMesh = -1;
	ZoomProgress = 0.0f;
	LHPoint position;
	LHPoint focus;
	lh3dcamera->GetCamera(NULL, lh3dcamera->Duration, &position, &focus);
	EndPosition = position;
	LHPoint direction = focus - position;
	Heading = atan360(direction.x, direction.z) + HALF_PI_F;
	Pitch = CHALLENGE_ROOM_CAMERA_DEFAULT_PITCH;
	Height = CHALLENGE_ROOM_CAMERA_DEFAULT_HEIGHT;
	ZoomMin = CHALLENGE_ROOM_CAMERA_MIN_HEIGHT;
	ZoomMax = CHALLENGE_ROOM_CAMERA_MAX_HEIGHT;
	ClickedDoor = -1;
	HeadingZoomer.SetPosition(Heading);
	PitchZoomer.SetPosition(Pitch);
	HeightZoomer.SetPosition(Height);
}

void ChallengeRoomCamera::Close()
{
	InnerCamera::Close();
}

void ChallengeRoomCamera::Update(InnerRoom* room, float delta_time, int mouse_message, int right_button,
                                 const LHCoord& coord, bool pressed_outside_control)
{
	InnerCamera::Update(room, delta_time, mouse_message, right_button, coord, pressed_outside_control);
}

void ChallengeRoomCamera::UpdateState(InnerRoom* room, float delta_time, int mouse_message, int right_button,
                                      const LHCoord& coord, bool pressed_outside_control)
{
	if (NextState != State)
	{
		switch (NextState)
		{
		case INNER_CAMERA_STATE_FREE:
			IntroTime = 0.0f;
			FocusedSubMesh = -1;
			if (State == INNER_CAMERA_STATE_FOCUSED)
			{
				Height = CHALLENGE_ROOM_CAMERA_DEFAULT_HEIGHT;
			}
			State = INNER_CAMERA_STATE_FREE;
			break;
		case INNER_CAMERA_STATE_FOCUSED:
			State = INNER_CAMERA_STATE_FOCUSED;
			break;
		}
	}
	InnerCamera::UpdateState(room, delta_time, mouse_message, right_button, coord, pressed_outside_control);
}

void ChallengeRoomCamera::CalcPosFoc(LHPoint* pos, LHPoint* foc, InnerRoom* room)
{
	LHPoint        position;
	LHPoint        focus;
	const LHPoint& startPosition = Points[0];
	const LHPoint& endPosition = Points[1];
	const LHPoint& startFocus = Points[2];
	const LHPoint& endFocus = Points[3];
	position = startPosition + (endPosition - startPosition) * PitchZoomer.GetCurrentValue();
	focus = startFocus + (endFocus - startFocus) * PitchZoomer.GetCurrentValue();
	LHMatrix rotation;
	float    heading = HeadingZoomer.GetCurrentValue();
	rotation.SetRotationY(heading);
	rotation.TransformPoint(position);
	rotation.TransformPoint(focus);
	if (UseEndPosition)
	{
		EndPosition.y = 0.0f;
		position += EndPosition;
		focus += EndPosition;
	}
	else
	{
		position += room->Position;
		focus += room->Position;
	}
	position.y = HeightZoomer.GetCurrentValue() + position.y;
	focus.y = HeightZoomer.GetCurrentValue() + focus.y;
	if (ZoomProgress > 0.0f)
	{
		CLAMP(ZoomProgress, 0.0f, 1.0f);
		float  angle = ZoomProgress * PI_F;
		double cosine = cos(angle);
		float  scale = (1.0 - cosine) * 0.5;
		position += (ZoomPosition - position) * scale;
		focus += (ZoomFocus - focus) * scale;
	}
	else
	{
		ZoomProgress = 0.0f;
	}
	*pos = position;
	*foc = focus;
}

void ChallengeRoomCamera::UpdateMain(InnerRoom* room, float delta_time, int mouse_message, int right_button,
                                     const LHCoord& coord, bool pressed_outside_control)
{
	if (SetupBox::GetCurrentActiveBox() && GGame::g_game->GameOverStarted)
	{
		PrevMouseMessage = mouse_message = 0;
		TempleRoom::MouseHeld = false;
		TempleRoom::ScrollState = 0;
	}
	int door = CalcDoorHit(room, coord, CHALLENGE_ROOM_CAMERA_DOOR_RADIUS, false);
	HighlightedDoor = door == RoomType ? door : -1;
	if (Pitch < 0.0f)
	{
		Pitch = 0.0f;
	}
	if (Pitch > 1.0f)
	{
		Pitch = 1.0f;
	}
	if (Height < ZoomMin)
	{
		Height = ZoomMin;
	}
	if (Height > ZoomMax)
	{
		Height = ZoomMax;
	}
	HeadingZoomer.SetDestination(Heading, 0.2f);
	PitchZoomer.SetDestination(Pitch, 0.3f);
	HeightZoomer.SetDestination(Height, 0.15f);
	HeadingZoomer.Update(delta_time);
	PitchZoomer.Update(delta_time);
	HeightZoomer.Update(delta_time);
	CameraCaptured = true;
	if (State != INNER_CAMERA_STATE_FOCUSED)
	{
		if (ZoomProgress > 1.0f)
		{
			ZoomProgress = 1.0f;
		}
		ZoomProgress -= 0.7f * delta_time;
		if (ZoomProgress <= 0.0f)
		{
			ZoomProgress = 0.0f;
		}
	}
	float targetPitch = CHALLENGE_ROOM_CAMERA_MIN_PITCH +
	                    CHALLENGE_ROOM_CAMERA_PITCH_RANGE * (Height - CHALLENGE_ROOM_CAMERA_MIN_HEIGHT) /
	                        (CHALLENGE_ROOM_CAMERA_MAX_HEIGHT - CHALLENGE_ROOM_CAMERA_MIN_HEIGHT);
	if (SetupBox::GetCurrentActiveBox() && !UseEndPosition)
	{
		targetPitch = 0.0f;
	}
	Pitch += (targetPitch - Pitch) * (1.0 - exp(-1.0f * delta_time));
	CalcPosFoc(&CameraPosition, &CameraFocus, room);

	switch (State)
	{
	case INNER_CAMERA_STATE_FOCUSED:
		if (FocusedSubMesh < 0)
		{
			NextState = INNER_CAMERA_STATE_FREE;
		}
		CalcPosFoc(&current_pos, &CurrentFoc, room);
		Pitch = 0.5f;
		Height = current_pos.y;
		ZoomProgress += 0.75f * delta_time;
		if (ZoomProgress > 1.0f)
		{
			ZoomProgress = 1.0f;
		}
		if (mouse_message || GGame::g_game->control_map->IsActionPerformed(BINDABLE_ACTION_MOVE_LEFT) ||
		    GGame::g_game->control_map->IsActionPerformed(BINDABLE_ACTION_MOVE_RIGHT) ||
		    GGame::g_game->control_map->IsActionPerformed(BINDABLE_ACTION_MOVE_FORWARDS) ||
		    GGame::g_game->control_map->IsActionPerformed(BINDABLE_ACTION_MOVE_BACKWARDS))
		{
			GGame::g_game->script->StopScript("CitadelChallengeRoomScrollHelp");
			GGame::g_game->script->StopScript("CitadelSaveGameRoomScrollHelp");
			NextState = INNER_CAMERA_STATE_FREE;
			FocusExited = true;
			LHPoint position;
			LHPoint focus;
			position = current_pos;
			focus = CurrentFoc;
			LHPoint direction = focus - position;
			Heading = atan360(direction.x, direction.z) + HALF_PI_F;
			Height = ZoomMin;
			Pitch = CHALLENGE_ROOM_CAMERA_MIN_PITCH;
		}
		break;
	case INNER_CAMERA_STATE_FREE:
		if (FocusedSubMesh >= 0)
		{
			NextState = INNER_CAMERA_STATE_FOCUSED;
		}
		if (mouse_message)
		{
			if (!FocusExited && (ClickHitType == INNER_CAMERA_HIT_FLOOR || ClickHitType == INNER_CAMERA_HIT_WALL))
			{
				float angle = ClickAngle - HitAngle;
				if (angle < -PI_F)
				{
					angle += TWO_PI;
				}
				if (angle > PI_F)
				{
					angle -= TWO_PI;
				}
				Heading = HeadingZoomer.GetCurrentValue() + angle;
				Height = HeightZoomer.GetCurrentValue() + (ClickHeight - HitHeight);
				LastCoordX = coord.x;
				LastCoordY = coord.y;
			}
		}
		else
		{
			FocusExited = false;
		}
		if (!SetupBox::GetCurrentActiveBox())
		{
			UniverseRoom* universe = (UniverseRoom*)GGame::g_game->temple->GetRoom(TEMPLE_ROOM_UNIVERSE);
			if (GGame::g_game->temple->ActiveRoom == universe && universe->ShowHelpText)
			{
				float speed = CLAMPED(IntroTime, 0.0f, 1.0f);
				IntroTime += delta_time;
				Heading += speed * delta_time * CHALLENGE_ROOM_CAMERA_IDLE_SPEED;
			}
			else
			{
				if (GGame::g_game->control_map->IsActionPerformed(BINDABLE_ACTION_MOVE_LEFT))
				{
					Heading += delta_time;
				}
				if (GGame::g_game->control_map->IsActionPerformed(BINDABLE_ACTION_MOVE_RIGHT))
				{
					Heading -= delta_time;
				}
				Pitch = Pitch * 2.0f - 1.0f;
				if (GGame::g_game->control_map->IsActionPerformed(BINDABLE_ACTION_MOVE_FORWARDS))
				{
					Pitch -= delta_time * CHALLENGE_ROOM_CAMERA_PITCH_SPEED;
					Height -= CHALLENGE_ROOM_CAMERA_HEIGHT_SPEED * Pitch * delta_time;
				}
				if (GGame::g_game->control_map->IsActionPerformed(BINDABLE_ACTION_MOVE_BACKWARDS))
				{
					Pitch += delta_time * CHALLENGE_ROOM_CAMERA_PITCH_SPEED;
					Height -= CHALLENGE_ROOM_CAMERA_HEIGHT_SPEED * Pitch * delta_time;
				}
				Pitch = (Pitch / 2.0f) + 0.5f;
			}
		}
		else
		{
			float speed = CLAMPED(IntroTime, 0.0f, 1.0f);
			IntroTime += delta_time;
			if (!UseEndPosition)
			{
				Heading += speed * delta_time * CHALLENGE_ROOM_CAMERA_IDLE_SPEED;
			}
		}
		CalcPosFoc(&current_pos, &CurrentFoc, room);
		ZoomScale.x *= (ZoomProgress);
		ZoomScale.y *= (ZoomProgress);
		if (!PrevMouseMessage && mouse_message && door == RoomType)
		{
			if (GGame::g_game->GameOverStarted)
			{
				GGame::RequestorBox->Callback = GameOverBoxCallback;
				SetupBox::SetCurrentActiveBox(GGame::RequestorBox);
				GGame::RequestorBox->MessageBoxA(
					HelpTextDataBase::HelpTextDatabase.GetHelpText(HELP_TEXT_DIALOG_AREYOUSURESTART),
					MSGBOXSTYLE_YES_NO, 0);
			}
			else
			{
				ClickedDoor = door;
				DoorOffsets[0] = LHPoint(40.0f, 16.0f, 0.0f);
				DoorOffsets[1] = LHPoint(20.0f, 10.0f, 0.0f);
				LHMatrix rotation;
				rotation.SetRotationY(door * QUARTER_PI_F);
				rotation.TransformPoint(DoorOffsets[0]);
				rotation.TransformPoint(DoorOffsets[1]);
				DoorPosition = (DoorOffsets[0] + current_pos) * 0.5f;
				DoorFocus = (DoorOffsets[1] + CurrentFoc) * 0.5f;
				DoorPosition.y = DoorOffsets[0].y;
				NextState = INNER_CAMERA_STATE_THROUGH_DOOR;
				TargetRoom = TEMPLE_ROOM_WORLD;
			}
		}
		break;
	default:
		InnerCamera::UpdateMain(room, delta_time, mouse_message, right_button, coord, pressed_outside_control);
		break;
	}
}
