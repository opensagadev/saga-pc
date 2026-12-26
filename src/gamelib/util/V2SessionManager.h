#pragma once

#include "nu2api/nucore/common.h"

#ifdef __cplusplus

#include "editor/edcommon.h"

class V2Peer;

class V2PendingList : public CSList<V2Peer> {
  public:
    V2PendingList();
};

class V2ClosingList : public CSList<V2Peer> {
  public:
    V2ClosingList();
};
#endif
