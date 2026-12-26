#include <new>
#include "gamelib/net/NetMessagePc.h"
#include "gamelib/util/gamelib_util_types.h"
#include "nu2api/nucore/nuvuvec.h"

SAGA_DEFINE_VUVEC_SET()
SAGA_DEFINE_VUVEC_CONSTANTS()

/* The network message pool. */

inline void V2SessionManager::SetMessagePoolError() {
    error = (i32)0xa0001000;
}

void NetMessagePoolError(void) {
    theNetSessionManager->SetMessagePoolError();
}

extern "C" void fun_0060f2e0() {
}

NETMESSAGE::MessagePool NETMESSAGE::sm_poolMessageData;
