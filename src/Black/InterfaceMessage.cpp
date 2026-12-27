#include "InterfaceMessageProcess.h"
#include "InterfaceMessageBuffer.h"

#include <Lionhead/LHLib/ver5.0/LHWin.h>

#include "Interface.h"

#ifdef VERSION_BW1W100
#undef ORIGINAL_LINE
#define ORIGINAL_LINE(line) ((line) - 3)
#endif

LHReleasedOSFile GInterfaceMessageBuffer::RecordFile;

// clang-format off
GInterfaceMessageProcess GInterfaceMessageProcess::Table[INTERFACE_MESSAGE_TYPES_NO_BUTTON_PRESSED] = {
	{&GInterface::MessageSetScreenCursorXY, INTERFACE_MESSAGE_PROCESS_TYPE_COORD, &GInterface::LocalMessageSetScreenCursorXY, false},
	{(GInterfaceMessageCoordFunc)&GInterface::MessageSetSelect, INTERFACE_MESSAGE_PROCESS_TYPE_NO_ARGUMENT, NULL, true},
	{(GInterfaceMessageCoordFunc)&GInterface::MessageSetSelectLockOff, INTERFACE_MESSAGE_PROCESS_TYPE_NO_ARGUMENT, NULL, true},
	{(GInterfaceMessageCoordFunc)&GInterface::MessageSetApply, INTERFACE_MESSAGE_PROCESS_TYPE_NO_ARGUMENT, NULL, true},
	{(GInterfaceMessageCoordFunc)&GInterface::MessageSetApplyLockOff, INTERFACE_MESSAGE_PROCESS_TYPE_NO_ARGUMENT, NULL, true},
	{(GInterfaceMessageCoordFunc)&GInterface::MessageSetScrollZoomToPos, INTERFACE_MESSAGE_PROCESS_TYPE_NO_ARGUMENT, NULL, true},
	{(GInterfaceMessageCoordFunc)&GInterface::MessageSetDoubleApply, INTERFACE_MESSAGE_PROCESS_TYPE_NO_ARGUMENT, NULL, true},
};
// clang-format on

bool32_t GInterface::MessageSetSelect()
{
	if (!flags.IsLocked() || flags.IsLandscapeLocked())
	{
		flags.Select = 1;
	}
	flags.SelectHeld = 1;
	return true;
}

bool32_t GInterface::MessageSetSelectLockOff()
{
	flags.SelectLockOff = 1;
	flags.SelectHeld = 0;
	return true;
}

bool32_t GInterface::MessageSetApply()
{
	if (!flags.IsLocked() || flags.IsLandscapeLocked())
	{
		flags.SetApply();
	}
	flags.SetZoom();
	return true;
}

bool32_t GInterface::MessageSetDoubleApply()
{
	if (!flags.LockFlags || flags.LandscapeLocked)
	{
		flags.DoubleApply = 1;
		if (!flags.LockFlags || flags.LandscapeLocked)
		{
			flags.Apply = 1;
		}
		flags.SetZoom();
	}
	flags.SetZoom();
	return true;
}

bool32_t GInterface::MessageSetApplyLockOff()
{
	flags.ApplyLockOff = 1;
	flags.Zoom = 0;
	return true;
}

bool32_t GInterface::MessageSetScreenCursorXY(LHCoord* coord)
{
	LHCoord change(coord->X() - ScreenCursorXY.X(), coord->Y() - ScreenCursorXY.Y());
	SetScreenCursorChangeXY(&change);
	ScreenCursorXY = *coord;
	UpdateHelpProfile();
	return true;
}

bool32_t GInterface::MessageSetScrollZoomToPos()
{
	if (IsActive() && ActionState != INTERFACE_ACTION_STATE_GUI)
	{
		flags.DoubleClicked = 1;
	}
	return true;
}

bool32_t GInterface::LocalMessageSetScreenCursorXY(LHCoord* coord)
{
	AddLocalScreenCursorXY(coord);
	SendScreenCursorCollision(coord);
	AddToRSystem(coord);
	return true;
}

void GInterface::PreMessageProcess()
{
	if (!flags.IsLocked())
	{
		flags.Flags = 0;
	}
}

void GInterface::ProcessMessageBuffer()
{
	GInterfaceCollide collide = GetCollide();
	bool32_t          processed = false;

	if (IsPlayBack(0))
	{
		NextPlayBack(0, &processed);
	}
	else
	{
		for (int i = 0; i < MessageBuffers.Count; i++)
		{
			PreMessageProcess();
			GInterfaceMessage* message = &MessageBuffers.Messages[(unsigned short)i];
			MessageBuffers.RecordCheck(message);
			processed |= ProcessMessage(message);
		}
	}

	if (!processed)
	{
		InterfaceActionProcess();
	}
	MessageBuffers.Count = 0;
	if (flags.IsLocked())
	{
		collide.SetObject(Collide.GetObjectA(), FLT_MAX);
	}
	Collide = collide;
}

bool32_t GInterface::ProcessMessage(GInterfaceMessage* message)
{
#ifndef VERSION_BW1W100
	if (!flags.IsLocked())
#endif
	{
		SetCollide(message->GetCollide());
	}

	bool32_t                   result = true;
	GInterfaceMessageCoordFunc process = GInterfaceMessageProcess::Get(message->Message).Process;
	if (process != NULL)
	{
		switch (GInterfaceMessageProcess::Get(message->Message).Type)
		{
		case INTERFACE_MESSAGE_PROCESS_TYPE_COORD:
			result = (this->*GInterfaceMessageProcess::Get(message->Message).Process)(&message->Position);
			break;
		case INTERFACE_MESSAGE_PROCESS_TYPE_NO_ARGUMENT:
			result = (this->*(GInterfaceMessageFunc)GInterfaceMessageProcess::Get(message->Message).Process)();
			break;
		}
	}

	if (result == true)
	{
		process = GInterfaceMessageProcess::Get(message->Message).LocalProcess;
		if (process != NULL)
		{
			switch (GInterfaceMessageProcess::Get(message->Message).Type)
			{
			case INTERFACE_MESSAGE_PROCESS_TYPE_COORD:
				(this->*GInterfaceMessageProcess::Get(message->Message).LocalProcess)(&message->Position);
				break;
			case INTERFACE_MESSAGE_PROCESS_TYPE_NO_ARGUMENT:
				(this->*(GInterfaceMessageFunc)GInterfaceMessageProcess::Get(message->Message).LocalProcess)();
				break;
			}
		}
	}

	if (GInterfaceMessageProcess::Get(message->Message).AlwaysProcess || flags.IsSelect())
	{
		InterfaceActionProcess();
		return true;
	}
	return false;
}

bool32_t GInterface::SendMessageA(INTERFACE_MESSAGE_TYPES message, LHCoord* coord)
{
	if (GInterfaceMessageProcess::Table[message].Process != NULL)
	{
		if (GInterfaceMessageProcess::Table[message].Type != INTERFACE_MESSAGE_PROCESS_TYPE_COORD)
		{
			return false;
		}
		MessageBuffers.Add(message, &Collide, coord);
	}
	return true;
}

bool32_t GInterface::SendMessageA(INTERFACE_MESSAGE_TYPES message)
{
	if (GInterfaceMessageProcess::Table[message].Process != NULL)
	{
		if (GInterfaceMessageProcess::Table[message].Type != INTERFACE_MESSAGE_PROCESS_TYPE_NO_ARGUMENT)
		{
			return false;
		}
		MessageBuffers.Add(message, &Collide);
	}
	return true;
}

GInterfaceMessageBuffer::~GInterfaceMessageBuffer()
{
	if (Messages != NULL)
	{
		delete[] Messages;
		Messages = NULL;
	}
}

bool32_t GInterfaceMessageBuffer::Init(unsigned short size)
{
	if (Messages == NULL)
	{
		Messages = NEW(308) GInterfaceMessage[size];
		Capacity = size;
	}
	Count = 0;
	return Messages != NULL;
}

bool32_t GInterfaceMessageBuffer::Add(INTERFACE_MESSAGE_TYPES message, GInterfaceCollide* collide, LHCoord* position)
{
	if (Count < Capacity)
	{
		GInterfaceMessage* entry = &Messages[Count++];
		entry->SetMessage(message);
		entry->SetCollide(collide);
		entry->Position = *position;
		return true;
	}
	return false;
}

bool32_t GInterfaceMessageBuffer::Add(INTERFACE_MESSAGE_TYPES message, GInterfaceCollide* collide)
{
	if (Count < Capacity)
	{
		GInterfaceMessage* entry = &Messages[Count++];
		entry->SetMessage(message);
		entry->SetCollide(collide);
		return true;
	}
	return false;
}
