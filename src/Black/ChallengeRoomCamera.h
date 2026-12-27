#ifndef BW1_DECOMP_CHALLENGE_ROOM_CAMERA_INCLUDED_H
#define BW1_DECOMP_CHALLENGE_ROOM_CAMERA_INCLUDED_H

#include <assert.h> /* For static_assert */
#include <stdint.h> /* For int32_t */

#include <Lionhead/LH3DLib/development/LHPoint.h> /* For struct LHPoint */
#include <Lionhead/LH3DLib/development/Zoomer.h>  /* For struct Zoomer */

#include "InnerCamera.h" /* For struct InnerCamera */

#define CHALLENGE_ROOM_CAMERA_DEFAULT_PITCH  0.6f
#define CHALLENGE_ROOM_CAMERA_DEFAULT_HEIGHT 6.0f
#define CHALLENGE_ROOM_CAMERA_MIN_HEIGHT     9.0f
#define CHALLENGE_ROOM_CAMERA_MAX_HEIGHT     80.0f
#define CHALLENGE_ROOM_CAMERA_DOOR_RADIUS    87.0f
#define CHALLENGE_ROOM_CAMERA_MIN_PITCH      0.2f
#define CHALLENGE_ROOM_CAMERA_PITCH_RANGE    0.6f
#define CHALLENGE_ROOM_CAMERA_PITCH_SPEED    1.85f
#define CHALLENGE_ROOM_CAMERA_HEIGHT_SPEED   30.0f
#define CHALLENGE_ROOM_CAMERA_IDLE_SPEED     0.25f

struct ChallengeRoomCamera : public InnerCamera
{
	Zoomer  HeadingZoomer;
	Zoomer  PitchZoomer;
	Zoomer  HeightZoomer;
	float   Heading;
	float   Pitch;
	float   Height;
	float   ZoomMin;
	float   ZoomMax;
	int     ClickedDoor;
	int32_t RoomType;
	LHPoint Points[4];
	bool    UseEndPosition;
	LHPoint EndPosition;
	bool    FocusExited;

	// BW1W120 00785300 BW1M119 011bf8a0
	virtual void Init(char* file_name);
	// BW1W120 00785250 BW1M119 011bfa50
	virtual void Reinit();
	// BW1W120 007854c0 BW1M119 011bf840
	virtual void Close();
	// BW1W120 007854d0 BW1M119 011bf7d0
	virtual void Update(InnerRoom* room, float delta_time, int mouse_message, int right_button, const LHCoord& coord,
	                    bool pressed_outside_control);
	// BW1W120 007859d0 BW1M119 011be730
	virtual void UpdateMain(InnerRoom* room, float delta_time, int mouse_message, int right_button,
	                        const LHCoord& coord, bool pressed_outside_control);
	// BW1W120 00785500 BW1M119 011bf700
	virtual void UpdateState(InnerRoom* room, float delta_time, int mouse_message, int right_button,
	                         const LHCoord& coord, bool pressed_outside_control);

	// BW1W120 00785580 BW1M119 011bf2f0
	void CalcPosFoc(LHPoint* pos, LHPoint* foc, InnerRoom* room);
};

static_assert(sizeof(ChallengeRoomCamera) == 0x55c, "Data type is of wrong size");

#endif /* BW1_DECOMP_CHALLENGE_ROOM_CAMERA_INCLUDED_H */
