#ifndef BW1_DECOMP_INTERFACE_COLLIDE_INLINE_INCLUDED_H
#define BW1_DECOMP_INTERFACE_COLLIDE_INLINE_INCLUDED_H

#include "InterfaceCollide.h"

inline void GInterfaceCollide::ClearPos()
{
	pos.Clear();
	PosDistance = FLT_MAX;
}

inline void GInterfaceCollide::ClearBubble()
{
	bubble = NULL;
	BubbleDistance = FLT_MAX;
}

inline float GInterfaceCollide::GetObjectDistance() const
{
	return ObjectDistance;
}

#endif /* BW1_DECOMP_INTERFACE_COLLIDE_INLINE_INCLUDED_H */
