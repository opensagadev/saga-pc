#include <new>
#include "gamelib/util/gamelib_util_types.h"
#include "nu2api/nucore/nustring.h"
#include "nu2api/nucore/nuvuvec.h"

SAGA_DEFINE_VUVEC_SET()
SAGA_DEFINE_VUVEC_CONSTANTS()

/* Network file transfer manager. Only the bookkeeping survives on PC; the
 * transfer bodies are empty. */

i32 FtpFile::CompareAddress(const NetAddress &other) const {
    return memcmp(&other, &address, sizeof(address));
}

i32 FtpFile::MatchesAddress(const NetAddress &other) const {
    return CompareAddress(other) == 0;
}

const u32 *FtpFile::GetAddress() const {
    return &address;
}

i32 FtpFile::GetDirection() const {
    return direction;
}

char *FtpFile::GetFileName() {
    return name;
}

i32 FtpFile::GetBytesLeft() const {
    return size - transferred;
}

void NetFtpManager::Init() {
    theTTNetwork.AddListener(this, 2, "FTP");
}

i32 NetFtpManager::Send(const char *name, const void *data, i32 size, const NetAddress &address) {
    return 0;
}

i32 NetFtpManager::Get(const char *name, void *buffer, i32 capacity, const NetAddress &address) {
    return 0;
}

i32 NetFtpManager::Abort(const char *name, const NetAddress &address, i32 direction, i32 reason) {
    return 0;
}

const FtpFileSlot *NetFtpManager::GetTransfers() const {
    return files.items;
}

void NetFtpManager::Update() {
}

void FtpFile::Init(i32 new_direction, const char *new_name, i32 new_size, const NetAddress &new_address, void *new_buffer,
                   i32 new_capacity) {
    address = new_address.address;
    direction = new_direction;
    accepted = 0;
    NuStrCpy(name, new_name);
    size = new_size;
    buffer = new_buffer;
    capacity = new_capacity;
    transferred = 0;
}

void FtpFile::Term() {
}

inline NETMESSAGE &NETMESSAGE::operator=(const NETMESSAGE &other) {
    if (data != NULL) {
        data->DropReference();
    }
    data = other.data;
    read_offset = other.read_offset;
    write_offset = other.write_offset;
    if (data != NULL) {
        data->AddReference();
    }
    return *this;
}

// NOLINTNEXTLINE(performance-unnecessary-value-param): the original copies the message, its mangled name says so
void NetFtpManager::Receive(NETMESSAGE message, u8 channel, const NetAddress &address) {
}

i32 FtpFile::Accept(i32 new_capacity, void *new_buffer) {
    switch (direction) {
        case 1:
            buffer = new_buffer;
            size = new_capacity;
            capacity = new_capacity;
            accepted = 1;
            break;
        case 2:
            if (size > capacity) {
                return (i32)0xa0210001;
            }
            buffer = new_buffer;
            capacity = new_capacity;
            accepted = 1;
            break;
        default:
            return (i32)0xa0210000;
    }
    return 0;
}

i32 FtpFile::Accept(i32 new_size) {
    if (new_size > capacity) {
        return (i32)0xa0210001;
    }
    size = new_size;
    accepted = 1;
    return 0;
}

i32 FtpFile::Accept() {
    accepted = 1;
    return 0;
}

extern "C" void fun_00617400() {
}

void FtpFile::RecvData(NETMESSAGE &message) {
}

u32 NETMESSAGE::GetReferenceCount() const {
    if (data == NULL) {
        return 0;
    }
    return data->GetReferences();
}

FtpFile *NetFtpManager::FindTransfer(const char *name, const NetAddress &address, i32 direction) {
    for (FtpFileSlot *slot = files.Begin(); slot != files.End(); ++slot) {
        if (slot->InUse() && slot->GetItem()->CompareAddress(address) == 0 && NuStrICmp(slot->GetItem()->name, name) == 0 &&
            (direction == 0 || slot->GetItem()->direction == direction)) {
            return slot->GetItem();
        }
    }
    return NULL;
}

const FtpFile *NetFtpManager::FindTransfer(const char *name, const NetAddress &address, i32 direction) const {
    for (const FtpFileSlot *slot = files.Begin(); slot != files.End(); ++slot) {
        if (slot->InUse() && slot->GetItem()->CompareAddress(address) == 0 && NuStrICmp(slot->GetItem()->name, name) == 0 &&
            (direction == 0 || slot->GetItem()->direction == direction)) {
            return slot->GetItem();
        }
    }
    return NULL;
}

NetFtpManager::NetFtpManager() {
    transfer_id = 0;
}

NetFtpManager::~NetFtpManager() {
}

/* Once an accepted send's message is no longer shared, start a fresh one. */
void FtpFile::Update() {
    if (direction == 1 && message.GetReferenceCount() == 1 && accepted == 1) {
        message = NETMESSAGE(0xc);
    }
}

void NetFtpManager::Term() {
    Reset();
    theTTNetwork.RemoveListener(this, 2);
}

inline FtpFile::~FtpFile() {
}

void NetFtpManager::Reset() {
    for (FtpFileSlot *slot = files.Begin(); slot != files.End(); ++slot) {
        if (slot->InUse()) {
            theTTNetwork.FtpComplete(slot->GetItem(), (i32)0xa0200001);
            slot->GetItem()->Term();
            slot->Close();
        }
    }
}

void NetFtpManager::PeerLeft(const NetAddress &address, i32 reason) {
    for (FtpFileSlot *slot = files.Begin(); slot != files.End(); ++slot) {
        if (slot->InUse() && slot->GetItem()->CompareAddress(address) == 0) {
            theTTNetwork.FtpComplete(slot->GetItem(), (i32)0xa0200001);
            slot->GetItem()->Term();
            slot->Close();
        }
    }
}
