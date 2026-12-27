#include "TextConversion.h"

#include <string.h>
#include <windows.h>

#ifndef VERSION_BW1W100
#include <Lionhead/LHLib/ver5.0/LHWin.h>

#include "MobileWallHug.h"
#include "SubCollide.h"
#endif

TextConversion::TextConversion(wchar_t* text)
{
	int size = (int)wcslen(text) + 2;
	Wide = new wchar_t[size];
	wcscpy(Wide, text);
	Narrow = new char[size];
	int length = WideCharToMultiByte(CP_ACP, 0, text, -1, Narrow, size, NULL, NULL);
	Narrow[length] = 0;
}

TextConversion::TextConversion(char* text)
{
	Narrow = new char[strlen(text) + 2];
	strcpy(Narrow, text);
	int size = MultiByteToWideChar(CP_ACP, MB_PRECOMPOSED, text, -1, Wide, 0);
	Wide = new wchar_t[size + 1];
	int length = MultiByteToWideChar(CP_ACP, MB_PRECOMPOSED, text, (int)strlen(text), Wide, size);
	Wide[length] = 0;
}

TextConversion::~TextConversion()
{
	if (Narrow != NULL)
	{
		delete Narrow;
	}
	if (Wide != NULL)
	{
		delete Wide;
	}
}

#ifndef VERSION_BW1W100

struct TOMPathPoint
{
	int Priority;
	int Index;

	// BW1W120 00735b80 BW1M119 null
	TOMPathPoint(int priority, int index);
	// BW1W120 00735ba0 BW1M119 null
	TOMPathPoint();
};

static_assert(sizeof(TOMPathPoint) == 0x8, "TOMPathPoint size is incorrect");

class TOMPriorityQueue
{
public:
	TOMPathPoint* Points;
	int           Count;

	// BW1W120 007359b0 BW1M119 null
	TOMPathPoint Pop();
	// BW1W120 007359f0 BW1M119 null
	void Push(TOMPathPoint point);
	// BW1W120 00735a20 BW1M119 null
	TOMPriorityQueue(int capacity);
	// BW1W120 00735a80 BW1M119 null
	~TOMPriorityQueue();
	// BW1W120 00735a90 BW1M119 null
	void Swap(int first, int second);
	// BW1W120 00735af0 BW1M119 null
	void SiftDown(int index);
	// BW1W120 00735b40 BW1M119 null
	void SiftUp(int index);
};

struct TOMPathState
{
	uint32_t Direction : 2;
	uint32_t Direct : 1;
	uint32_t Reverse : 1;
	uint32_t Distance : 12;
};

static_assert(sizeof(TOMPathState) == 0x4, "TOMPathState size is incorrect");

class TOMNavigator
{
public:
	SubCollideBlockPos Waypoints[6];
	uint32_t           Blocked : 1;
	uint32_t : 1;
	uint32_t     NumWaypoints : 6;
	TOMPathState State;

	// BW1W120 00735bb0 BW1M119 null
	bool IsBlocked(SubCollideBlockPos& pos, float, int collide_type);
	// BW1W120 00735bf0 BW1M119 null
	bool IsWater(SubCollideBlockPos& pos, float, int collide_type);
	// BW1W120 00735c30 BW1M119 null
	int TracePath(SubCollideBlockPos start, SubCollideBlockPos goal, SubCollideBlockPos* path, TOMPathState state,
	              TOMPathState* states, float radius, int collide_type, int max_length);
	// BW1W120 007364f0 BW1M119 null
	bool NextWaypoint(int& searches, float radius, int collide_type);
	// BW1W120 007365e0 BW1M119 null
	int SimplifyPath(int first, int last, SubCollideBlockPos* path, float radius, int collide_type);
	// BW1W120 00736ae0 BW1M119 null
	void RemoveLoops(int current, int last, SubCollideBlockPos* path, float, int);
	// BW1W120 00736c20 BW1M119 null
	bool FindPath(SubCollideBlockPos start, SubCollideBlockPos goal, SubCollideBlockPos& next, int& searches,
	              float radius, int collide_type, SubCollideBlockPos* path);
};

// BW1W120 00736490 BW1M119 null
int GetBlockDistance(SubCollideBlockPos& from, SubCollideBlockPos& to);
// BW1W120 00736f66 BW1M119 null
TOMPathState InitialPathState();

TOMPathPoint TOMPriorityQueue::Pop()
{
	Count--;
	Swap(0, Count);
	SiftDown(0);
	return Points[Count];
}

void TOMPriorityQueue::Push(TOMPathPoint point)
{
	Points[Count] = point;
	Count++;
	SiftUp(Count - 1);
}

TOMPriorityQueue::TOMPriorityQueue(int capacity)
{
	Count = 0;
	Points = NEW(31) TOMPathPoint[capacity];
}

TOMPriorityQueue::~TOMPriorityQueue()
{
	delete[] Points;
}

void TOMPriorityQueue::Swap(int first, int second)
{
	TOMPathPoint temp;
	temp = Points[first];
	Points[first] = Points[second];
	Points[second] = temp;
}

void TOMPriorityQueue::SiftDown(int index)
{
	while (true)
	{
		int child = index * 2 + 1;
		int right = index * 2 + 2;
		if (right < Count)
		{
			if (Points[right].Priority > Points[child].Priority)
			{
				child = right;
			}
		}
		else if (child >= Count)
		{
			break;
		}
		if (Points[child].Priority <= Points[index].Priority)
		{
			break;
		}
		Swap(child, index);
		index = child;
	}
}

void TOMPriorityQueue::SiftUp(int index)
{
	while (index != 0)
	{
		int parent = (index - 1) / 2;
		if (Points[parent].Priority >= Points[index].Priority)
		{
			break;
		}
		Swap(parent, index);
		index = parent;
	}
}

TOMPathPoint::TOMPathPoint(int priority, int index)
{
	Index = index;
	Priority = priority;
}

TOMPathPoint::TOMPathPoint()
{
	Index = 0;
	Priority = 0;
}

bool TOMNavigator::IsBlocked(SubCollideBlockPos& pos, float, int collide_type)
{
	switch (pos.Collide(collide_type))
	{
	case SUB_COLLIDE_RESULT_FIXED:
	case SUB_COLLIDE_RESULT_WATER:
	case SUB_COLLIDE_RESULT_BLOCKED:
		return true;
	case SUB_COLLIDE_RESULT_CLEAR:
	case SUB_COLLIDE_RESULT_PASSABLE:
		return false;
	}
	return false;
}

bool TOMNavigator::IsWater(SubCollideBlockPos& pos, float, int collide_type)
{
	switch (pos.Collide(collide_type))
	{
	case SUB_COLLIDE_RESULT_WATER:
		return true;
	case SUB_COLLIDE_RESULT_FIXED:
	case SUB_COLLIDE_RESULT_CLEAR:
	case SUB_COLLIDE_RESULT_PASSABLE:
	case SUB_COLLIDE_RESULT_BLOCKED:
		return false;
	}
	return false;
}

int TOMNavigator::TracePath(SubCollideBlockPos start, SubCollideBlockPos goal, SubCollideBlockPos* path,
                            TOMPathState state, TOMPathState* states, float radius, int collide_type, int)
{
	SubCollideBlockPos alternatePath[TOM_MAX_PATH_LENGTH];
	TOMPathState       alternateStates[TOM_MAX_PATH_LENGTH];
	SubCollideBlockPos pos = start;
	SubCollideBlockPos alternate = start;
	TOMPathState       alternateState = state;
	state.Reverse = false;
	int                length = 0;
	int                wallStart = 0;
	SubCollideBlockPos contact = start;
	int                wallX, wallZ;
	switch (state.Direction)
	{
	case TOM_DIRECTION_POSITIVE_Z:
		wallX = 0;
		wallZ = 1;
		break;
	case TOM_DIRECTION_POSITIVE_X:
		wallX = 1;
		wallZ = 0;
		break;
	case TOM_DIRECTION_NEGATIVE_Z:
		wallX = 0;
		wallZ = -1;
		break;
	case TOM_DIRECTION_NEGATIVE_X:
		wallX = -1;
		wallZ = 0;
		break;
	}
	int                altX = wallX;
	int                altZ = wallZ;
	SubCollideBlockPos origin = start;
	int                dx = goal.X() - start.X();
	int                dz = goal.Z() - start.Z();
	int                stepX = dx > 0 ? 1 : -1;
	int                stepZ = dz > 0 ? 1 : -1;

	while ((pos.X() - origin.X() != dx || pos.Z() - origin.Z() != dz) && length < TOM_MAX_PATH_LENGTH)
	{
		SubCollideBlockPos next;
		if (state.Direct)
		{
			path[length] = pos;
			states[length] = state;
			length++;
			int  error = (pos.X() - origin.X()) * dz - (pos.Z() - origin.Z()) * dx;
			bool moveZ = error * stepZ * stepX > 0 || pos.X() == goal.X();
			next = pos;
			if (moveZ)
			{
				next.Z() += stepZ;
			}
			else
			{
				next.X() += stepX;
			}
			if (IsBlocked(next, radius, collide_type))
			{
				state.Direct = false;
				wallStart = length;
				if (moveZ)
				{
					wallZ = altZ = stepZ;
					wallX = altX = 0;
					state.Direction = stepZ > 0 ? TOM_DIRECTION_POSITIVE_Z : TOM_DIRECTION_NEGATIVE_Z;
				}
				else
				{
					wallX = altX = stepX;
					wallZ = altZ = 0;
					state.Direction = stepX > 0 ? TOM_DIRECTION_POSITIVE_X : TOM_DIRECTION_NEGATIVE_X;
				}
				contact = pos;
				state.Distance = GetBlockDistance(contact, goal);
				alternateState = state;
				alternate = pos;
			}
			else
			{
				pos = next;
			}
			continue;
		}

		path[length] = pos;
		states[length] = state;
		alternateStates[length] = alternateState;
		alternatePath[length] = alternate;
		length++;
		next = pos;
		next.Z() += wallX;
		next.X() -= wallZ;
		if (IsBlocked(next, radius, collide_type))
		{
			switch (state.Direction)
			{
			case TOM_DIRECTION_POSITIVE_Z:
				state.Direction = TOM_DIRECTION_NEGATIVE_X;
				break;
			case TOM_DIRECTION_POSITIVE_X:
				state.Direction = TOM_DIRECTION_POSITIVE_Z;
				break;
			case TOM_DIRECTION_NEGATIVE_Z:
				state.Direction = TOM_DIRECTION_POSITIVE_X;
				break;
			case TOM_DIRECTION_NEGATIVE_X:
				state.Direction = TOM_DIRECTION_NEGATIVE_Z;
				break;
			}
			int oldX = wallX;
			wallX = -wallZ;
			wallZ = oldX;
		}
		else
		{
			pos = next;
			switch (state.Direction)
			{
			case TOM_DIRECTION_POSITIVE_Z:
				state.Direction = TOM_DIRECTION_POSITIVE_X;
				break;
			case TOM_DIRECTION_POSITIVE_X:
				state.Direction = TOM_DIRECTION_NEGATIVE_Z;
				break;
			case TOM_DIRECTION_NEGATIVE_Z:
				state.Direction = TOM_DIRECTION_NEGATIVE_X;
				break;
			case TOM_DIRECTION_NEGATIVE_X:
				state.Direction = TOM_DIRECTION_POSITIVE_Z;
				break;
			}
			int oldZ = wallZ;
			wallZ = -wallX;
			wallX = oldZ;
		}
		if (GetBlockDistance(pos, goal) < state.Distance)
		{
			state.Direct = true;
			dx = goal.X() - pos.X();
			dz = goal.Z() - pos.Z();
			origin = pos;
			stepX = dx > 0 ? 1 : -1;
			stepZ = dz > 0 ? 1 : -1;
		}
		else if (wallStart + TOM_MIN_WALL_STEPS < length && contact.X() == pos.X() && contact.Z() == pos.Z())
		{
			return -wallStart;
		}

		next = alternate;
		next.Z() -= altX;
		next.X() += altZ;
		if (IsBlocked(next, radius, collide_type))
		{
			switch (alternateState.Direction)
			{
			case TOM_DIRECTION_POSITIVE_Z:
				alternateState.Direction = TOM_DIRECTION_POSITIVE_X;
				break;
			case TOM_DIRECTION_POSITIVE_X:
				alternateState.Direction = TOM_DIRECTION_NEGATIVE_Z;
				break;
			case TOM_DIRECTION_NEGATIVE_Z:
				alternateState.Direction = TOM_DIRECTION_NEGATIVE_X;
				break;
			case TOM_DIRECTION_NEGATIVE_X:
				alternateState.Direction = TOM_DIRECTION_POSITIVE_Z;
				break;
			}
			int oldZ = altZ;
			altZ = -altX;
			altX = oldZ;
		}
		else
		{
			alternate = next;
			switch (alternateState.Direction)
			{
			case TOM_DIRECTION_POSITIVE_Z:
				alternateState.Direction = TOM_DIRECTION_NEGATIVE_X;
				break;
			case TOM_DIRECTION_POSITIVE_X:
				alternateState.Direction = TOM_DIRECTION_POSITIVE_Z;
				break;
			case TOM_DIRECTION_NEGATIVE_Z:
				alternateState.Direction = TOM_DIRECTION_POSITIVE_X;
				break;
			case TOM_DIRECTION_NEGATIVE_X:
				alternateState.Direction = TOM_DIRECTION_NEGATIVE_Z;
				break;
			}
			int oldX = altX;
			altX = -altZ;
			altZ = oldX;
		}
		if (GetBlockDistance(alternate, goal) < alternateState.Distance)
		{
			for (int i = wallStart; i < length; i++)
			{
				path[i] = alternatePath[i];
				states[i] = alternateStates[i];
			}
			pos = alternate;
			state = alternateState;
			state.Direct = true;
			dx = goal.X() - alternate.X();
			dz = goal.Z() - alternate.Z();
			origin = alternate;
			stepX = dx > 0 ? 1 : -1;
			stepZ = dz > 0 ? 1 : -1;
		}
		else if (wallStart + TOM_MIN_WALL_STEPS < length && contact.X() == alternate.X() &&
		         contact.Z() == alternate.Z())
		{
			return -wallStart;
		}
	}
	return length;
}

int GetBlockDistance(SubCollideBlockPos& from, SubCollideBlockPos& to)
{
	return abs(from.X() - to.X()) + abs(from.Z() - to.Z());
}

bool TOMNavigator::NextWaypoint(int& searches, float radius, int collide_type)
{
	if (NumWaypoints > 1)
	{
		if (searches > 0)
		{
			SubCollideBlockPos path[TOM_MAX_PATH_LENGTH];
			TOMPathState       states[TOM_MAX_PATH_LENGTH];
			NumWaypoints--;
			int length = TracePath(Waypoints[NumWaypoints], Waypoints[NumWaypoints - 1], path, State, states, radius,
			                       collide_type, TOM_MAX_PATH_LENGTH);
			if (length < 0)
			{
				length = -length;
			}
			int end = SimplifyPath(0, length - 1, path, radius, collide_type);
			RemoveLoops(0, length - 1, path, radius, collide_type);
			State = states[end];
			searches--;
		}
		return true;
	}
	return false;
}

int TOMNavigator::SimplifyPath(int first, int last, SubCollideBlockPos* path, float radius, int collide_type)
{
	if (first > last)
	{
		return last;
	}
	SubCollideBlockPos start = path[first];
	SubCollideBlockPos end = path[last];
	int                dx = end.X() - start.X();
	int                dz = end.Z() - start.Z();
	SubCollideBlockPos previous = start;
	uint32_t           deviations[TOM_MAX_PATH_LENGTH];
	TOMPriorityQueue   queue(last - first);
	int                i;
	for (i = first + 1; i < last; i++)
	{
		if (path[i].X() == TOM_REMOVED_POINT)
		{
			continue;
		}
		if (path[i].X() == previous.X() && path[i].Z() == previous.Z())
		{
			path[i].X() = TOM_REMOVED_POINT;
			deviations[i] = 0;
		}
		else
		{
			deviations[i] = abs((path[i].X() - end.X()) * dz - (path[i].Z() - end.Z()) * dx);
			previous = path[i];
			queue.Push(TOMPathPoint(deviations[i], i));
		}
	}

	while (queue.Count)
	{
		while (queue.Count)
		{
			i = queue.Pop().Index;
			if (deviations[i])
			{
				break;
			}
		}
		if (i == last)
		{
			break;
		}

		int x = path[i].X();
		int z = path[i].Z();
		int nextX, nextZ, prevX, prevZ;
		int next = i;
		do
		{
			next++;
			nextX = path[next].X();
			nextZ = path[next].Z();
		} while (nextX == TOM_REMOVED_POINT);
		int prev = i;
		do
		{
			prev--;
			prevX = path[prev].X();
			prevZ = path[prev].Z();
		} while (prevX == TOM_REMOVED_POINT);

		SubCollideBlockPos candidate = path[i];
		if (prevX == nextX && prevZ == nextZ)
		{
			path[i].X() = TOM_REMOVED_POINT;
			continue;
		}
		if (x == nextX && z == nextZ)
		{
			path[i].X() = TOM_REMOVED_POINT;
			continue;
		}
		if (x == prevX && z == prevZ)
		{
			path[i].X() = TOM_REMOVED_POINT;
			continue;
		}
		if (nextX != x)
		{
			if (prevZ != z)
			{
				candidate.X() = nextX;
				candidate.Z() = prevZ;
			}
		}
		else if (prevX != x)
		{
			candidate.X() = prevX;
			candidate.Z() = nextZ;
		}
		if (deviations[i] > abs((start.X() - candidate.X()) * dz - (start.Z() - candidate.Z()) * dx))
		{
			if (IsBlocked(candidate, radius, collide_type))
			{
				if (NumWaypoints >= ARRAY_SIZE(Waypoints))
				{
					NumWaypoints = 1;
				}
				Waypoints[NumWaypoints] = path[i];
				NumWaypoints++;
				return SimplifyPath(first, i, path, radius, collide_type);
			}
			path[i] = candidate;
			deviations[i] = abs((path[i].X() - start.X()) * dz - (path[i].Z() - start.Z()) * dx);
			queue.Push(TOMPathPoint(deviations[i], i));
		}
		else
		{
			deviations[i] = 0;
		}
	}
	return last;
}

void TOMNavigator::RemoveLoops(int current, int last, SubCollideBlockPos* path, float, int)
{
	int prevX = -1;
	int prevZ = -1;
	int x = -1;
	int z = -1;
	int previous;
	for (int i = current; i < last; i++)
	{
		if (path[i].X() == TOM_REMOVED_POINT)
		{
			continue;
		}
		if (x == path[i].X() && z == path[i].Z())
		{
			path[current].X() = TOM_REMOVED_POINT;
			path[i].X() = TOM_REMOVED_POINT;
			current = previous;
			prevX = x;
			prevZ = z;
			while (previous > 0)
			{
				previous--;
				x = path[previous].X();
				z = path[previous].Z();
				if (x != TOM_REMOVED_POINT)
				{
					break;
				}
			}
		}
		else
		{
			previous = current;
			x = prevX;
			z = prevZ;
			current = i;
			prevX = path[i].X();
			prevZ = path[i].Z();
		}
	}
}

bool TOMNavigator::FindPath(SubCollideBlockPos start, SubCollideBlockPos goal, SubCollideBlockPos& next, int& searches,
                            float radius, int collide_type, SubCollideBlockPos* path)
{
	SubCollideBlockPos localPath[TOM_MAX_PATH_LENGTH];
	TOMPathState       states[TOM_MAX_PATH_LENGTH];
	int                end;
	int                i;
	path = path ? path : localPath;
	Blocked = false;
	NumWaypoints = 1;
	Waypoints[0] = goal;
	if (searches <= 0)
	{
		Waypoints[NumWaypoints] = goal;
		NumWaypoints++;
	}
	else
	{
		int length =
			TracePath(start, goal, path, InitialPathState(), states, radius, collide_type, TOM_MAX_PATH_LENGTH);
		if (length < 0)
		{
			int startDistance = GetBlockDistance(goal, start);
			int endDistance = GetBlockDistance(goal, path[-length - 1]);
			if (startDistance <= endDistance)
			{
				if (start.X() != goal.X() || start.Z() != goal.Z())
				{
					NumWaypoints = 1;
					Blocked = true;
					return false;
				}
				length = -length;
			}
			else
			{
				length = -length;
			}
		}
		end = SimplifyPath(0, length - 1, path, radius, collide_type);
		searches--;
		RemoveLoops(0, end, path, radius, collide_type);
		i = 0;
		do
		{
			i++;
			while (i < length && i > end)
			{
				NextWaypoint(searches, radius, collide_type);
				i = 0;
			}
		} while (i < length && path[i].X() == TOM_REMOVED_POINT &&
		         (path[i].X() != next.X() || path[i].Z() != next.Z()));
		if (i < length)
		{
			next = path[i];
		}
		else
		{
			next = start;
		}
		State = states[end];
	}
	return true;
}

TOMPathState InitialPathState()
{
	TOMPathState state;
	state.Direction = TOM_DIRECTION_POSITIVE_Z;
	state.Direct = true;
	state.Reverse = false;
	return state;
}

#endif
