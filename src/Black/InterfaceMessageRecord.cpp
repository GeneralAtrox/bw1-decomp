#include "ColourConstants.h"
#include "InterfaceMessageBuffer.h"

#include "ControlHand.h"
#include "Creature.h"
#include "Game.h"
#include "InterfaceStatus.h"
#include "Object.h"
#include "Player.h"
#include "PlayerName.h"
#include "Camera.h"
#include "CameraModeNew3.h"
#include "HelpSystem.h"
#include "LeashStatus.h"
#include "Script.h"
#include "Utils.h"
#include <Lionhead/LH3DLib/development/LH3DDivers.h>
#include <Lionhead/LH3DLib/development/LH3DTech.h>
#include <Lionhead/LHLib/ver5.0/LHScreen.h>
#include <Lionhead/LHLib/ver5.0/LHSystem.h>

#ifdef VERSION_BW1W130
#include <P5/P5dll.h>
#include <P5/P5Motion.h>
#endif

#include "Interface.h"

#include "InterfaceCollideInline.h"

// BW1W120 0054a770 BW1M119 0107d6c0
void SetTurnOffMouseMove(bool turn_off);

// BW1W120 00d18854 BW1M119 01b1de08
static uint32_t PlayBackPosition;
// BW1W120 00d18858 BW1M119 01b1de04
static uint32_t PlayBackSize;

#ifndef VERSION_BW1W100
void GInterface::StartRecording()
{
	GGame::g_game->SetSpeed(1.0f);
	if (!GGame::g_game->help_system->WideScreen)
		GGame::g_game->help_system->SetWideScreen(true, 0);
	GGame::g_game->help_system->SetWideScreenTrasitionOff();
	MessageBuffers.StartRecording();
	ignore_special_mouse_moves = true;
}

void GInterface::EndRecording()
{
	MessageBuffers.EndRecording();
	ignore_special_mouse_moves = false;
}

bool32_t GInterface::IsRecording()
{
	return MessageBuffers.Recording;
}
#endif

void GInterface::StartPlayBack(char* path, uint32_t task, bool32_t without_hand_modify)
{
	if (!without_hand_modify)
	{
		if (GetStatus()->HandHoldingSomething)
			InterfaceActionSetEmptyHandPacket();
		GetPlayer()->CancelAllSpellsCharging(GetStatus());
		if (GetStatus()->LeashStatus->IsActivated() && GetStatus()->LeashStatus->ObjectAttachedTo == NULL)
			GetStatus()->LeashStatus->SetOn(GetPlayer()->GetCreature(), false);
	}
	if (PlayBack)
		EndPlayBack();
	GGame::g_game->SetSpeed(1.0f);
	PlayBackTask = task;
	if (!GGame::g_game->help_system->WideScreen)
		GGame::g_game->help_system->SetWideScreen(true, 0);
	GGame::g_game->help_system->SetWideScreenTrasitionOff();
	GGame::g_game->MyInterface()->SetActive(true);
	LH_FILE_RESULT result;
	if (path != NULL)
		result = file.Open(path, LH_FILE_READ_ONLY);
	else
		result = file.Open(INTERFACE_RECORD_FILE_PATH, LH_FILE_READ_ONLY);
	file.Seek(0, LH_SEEK_END, &PlayBackSize);
	file.Seek(0, LH_SEEK_BEGIN, NULL);
	PlayBackPosition = 0;
	if (result == LH_FILE_RESULT_OK)
	{
		PlayBackStartTime = NextPlayBack(true, NULL);
		PlayBackStartRenderTime = GGame::g_game->RenderTime;
		PlayBack = true;
		SetTurnOffMouseMove(true);
	}
	else
	{
		PlayBack = false;
	}
}

int GInterface::NextPlayBack(bool32_t single_record, bool32_t* processed)
{
	GInterfaceMessageRecord record;
	LHCoord                 coord;
	GInterfaceMessage       message;
	bool32_t                result = false;
	GInterfaceCollide       collide;
	size_t                  read;
	uint32_t                time = GGame::g_game->RenderTime;

	file.Read(&record, sizeof(record), &read);
	PlayBackPosition += read;
	GGame::g_game->SetSpeed(1.0f);
	uint32_t index = PlayBackPosition / sizeof(record);
	uint32_t count = PlayBackSize / sizeof(record);
	while (read == sizeof(record))
	{
		if (single_record || record.RenderTime - PlayBackStartTime <= time - PlayBackStartRenderTime)
		{
			if (!(GGame::g_game->script->HandDemoWithPause && GGame::g_game->script->HandDemoTrigger))
			{
				if (record.Message == INTERFACE_MESSAGE_TYPES_0)
				{
					LH3DWideScreen::GetScreenPos(record.ScreenPercentX, record.ScreenPercentY, &coord);
					LHSys.mouse.SetPosition(&coord);
#ifdef VERSION_BW1W130
					if (LHSystem::GloveActive)
					{
						nXPos = coord.X();
						nYPos = coord.Y();
					}
#endif
				}
				else
				{
					GGame::g_game->MyPlayer()->GetRenderHand()->ThrowInfo = record.ThrowInfo;
				}
				CameraModeNew3::ActiveTricons = record.ActiveTricons;
				CameraModeNew3::RotateTriconAngle = record.RotateTriconAngle;
				if (index < INTERFACE_PLAYBACK_NO_TRICONS_RECORDS ||
				    count - index < INTERFACE_PLAYBACK_NO_TRICONS_RECORDS)
					CameraModeNew3::ActiveTricons = 0;
				GGame::g_game->GetCamera()->SetPositionAndFocus(record.CameraPos, record.CameraFocus);
				LH3DTech::UpdateCamera(record.CameraPos, record.CameraFocus);
				if (record.KeyPressed != 0)
					GGame::g_game->script->HandDemoTrigger = true;
				collide = GetCollide();
				if (record.IsApplyMessage())
				{
					if (record.ObjectType == SCRIPT_OBJECT_TYPE_NONE)
					{
						collide.ClearObject();
					}
					else
					{
						Object* object;
						if ((object = collide.GetObjectA()) == NULL ||
						    record.ObjectType != object->GetScriptObjectType() ||
						    record.ObjectSubType != GScript::GetSubType(object) ||
						    GUtils::GetDistanceInMetres(object->Pos, record.ObjectPos) >=
						        INTERFACE_PLAYBACK_OBJECT_RADIUS)
						{
							object = (Object*)GScript::FindNearPos(record.ObjectPos, GScript::FindNearGeneralCheck,
							                                       record.ObjectType, record.ObjectSubType,
							                                       INTERFACE_PLAYBACK_OBJECT_RADIUS);
							if (object != NULL && object->IsObject())
							{
								collide.Clear();
								collide.SetObject(object, record.ObjectDistance);
							}
						}
					}
				}
				message.SetMessage(record.Message);
				message.SetCollide(&collide);
				message.Position = coord;
				result |= ProcessMessage(&message);
				if (single_record)
				{
					if (processed != NULL)
						*processed = result;
					return record.RenderTime;
				}
			}
			else
			{
				PlayBackStartRenderTime = time - (record.RenderTime - PlayBackStartTime);
				file.Seek(-(long)sizeof(record), LH_SEEK_CURRENT, NULL);
				PlayBackPosition -= sizeof(record);
				if (processed != NULL)
					*processed = result;
				return record.RenderTime;
			}
		}
		else
		{
			file.Seek(-(long)sizeof(record), LH_SEEK_CURRENT, NULL);
			PlayBackPosition -= sizeof(record);
			if (processed != NULL)
				*processed = result;
			return record.RenderTime;
		}
		file.Read(&record, sizeof(record), &read);
		PlayBackPosition += read;
	}
	EndPlayBack();
	if (processed != NULL)
		*processed = result;
	return record.RenderTime;
}

void GInterface::EndPlayBack()
{
	if (PlayBack)
	{
		if (GGame::g_game->help_system->WideScreenControl)
			GGame::g_game->MyInterface()->SetActive(false);
		file.Close();
		PlayBackSize = 0;
		PlayBackPosition = 0;
		PlayBack = false;
		PlayBackTask = 0;
		SetTurnOffMouseMove(false);
		GGame::g_game->script->HandDemoWithPause = false;
	}
}

#ifndef VERSION_BW1W100
void GInterfaceMessageBuffer::StartRecording()
{
	if (RecordFile.Open(INTERFACE_RECORD_FILE_PATH, LH_FILE_NEW) == LH_FILE_RESULT_OK)
		Recording = true;
	else
		Recording = false;
}

void GInterfaceMessageBuffer::EndRecording()
{
	Recording = false;
	RecordFile.Close();
}
#endif

bool32_t GInterfaceMessageRecord::IsApplyMessage()
{
	return Message == INTERFACE_MESSAGE_TYPES_APPLY_BUTTON_PRESSED ||
	       Message == INTERFACE_MESSAGE_TYPES_APPLY_BUTTON_RELEASED ||
	       Message == INTERFACE_MESSAGE_TYPES_APPLY_BUTTON_DOUBLE_CLICK;
}

void GInterfaceMessageBuffer::RecordCheck(GInterfaceMessage* message)
{
	GInterfaceMessageRecord record;
	if (Recording)
	{
		EnterCriticalSection(&MouseControl);
		// BW1W120 00d1885c BW1M119 016d4a60
		static uint32_t lastKey = 0;
		uint32_t        key = LHSystem::GetKeyboard().IsKeyDown(KB_SPACE);
		if (key != lastKey)
			lastKey = key;
		else
			key = 0;
		record.RenderTime = GGame::g_game->RenderTime;
		record.Message = message->Message;
		LH3DWideScreen::GetPercentage(message->Position, &record.ScreenPercentX, &record.ScreenPercentY);
		record.CameraPos = GGame::g_game->GetCamera()->CameraOriginZoomer.GetCurrentValue();
		record.CameraFocus = GGame::g_game->GetCamera()->CameraHeadingZoomer.GetCurrentValue();
		record.ActiveTricons = CameraModeNew3::ActiveTricons;
		record.RotateTriconAngle = CameraModeNew3::RotateTriconAngle;
		record.KeyPressed = key;
		record.ThrowInfo = GGame::g_game->MyPlayer()->GetRenderHand()->ThrowInfo;
		Object* object = message->GetCollide().GetObjectA();
		if (object != NULL && record.IsApplyMessage())
		{
			record.ObjectDistance = message->GetCollide().GetObjectDistance();
			record.ObjectPos = object->Pos;
			record.ObjectType = object->GetScriptObjectType();
			record.ObjectSubType = GScript::GetSubType(object);
		}
		else
		{
			record.ObjectDistance = 0.0f;
			record.ObjectPos.SetWholeX(0);
			record.ObjectPos.SetWholeZ(0);
			record.ObjectPos.SetAltitude(0.0f);
			record.ObjectType = SCRIPT_OBJECT_TYPE_NONE;
			record.ObjectSubType = INTERFACE_RECORD_NO_OBJECT_SUB_TYPE;
		}
		RecordFile.Write(&record, sizeof(record), NULL);
		LeaveCriticalSection(&MouseControl);
	}
}

bool32_t GInterface::IsPlayBack(unsigned long task) const
{
	if (task == 0 || task == PlayBackTask)
		return PlayBack;
	return false;
}
