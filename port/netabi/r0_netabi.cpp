
#include <stddef.h>

#include "Battlefront2/Source/NetComm.h"
#include "Battlefront2/Source/NetGame.h"
#include "Battlefront2/Source/NetSetup.h"
#include "Battlefront2/Source/pcNetSocket.h"

static_assert(__BYTE_ORDER__ == __ORDER_LITTLE_ENDIAN__,
              "the packet writer copies words in memory order: little-endian only");
static_assert(sizeof(unsigned int) == 4, "WriteBits' accumulator is 32 bits");
static_assert(sizeof(unsigned short) == 2, "the packed header group is a u16");
static_assert(sizeof(float) == 4, "Write(float) sends the raw 32-bit pattern");
static_assert(sizeof(bool) == 1, "group.Write(bool) = 1 bit; bool is 1 byte on MSVC");

static_assert((char)-1 < 0, "retail char is signed (-fsigned-char)");

static_assert(sizeof(NetArch) == 4, "retail enums are 4 bytes (-fno-short-enums)");

static_assert(sizeof(NetPacket) == 16, "NetPacket 16 B (retail 0x5d8ed0 / 0x5d8f00)");
static_assert(sizeof(NetBigPacket) == 1024, "NetBigPacket 1024 B (retail 0x01e65160->0x01ea5160)");
static_assert(sizeof(NetSmallPacket) == 128, "NetSmallPacket 128 B (retail 0x5d8ed0 sar 7)");
static_assert(sizeof(NetBigPacket) * MAX_BIG_PACKETS == 0x40000,
              "netBigPackets[0x100] is 0x40000 B in the retail image");
static_assert(sizeof(NetSmallPacket) * MAX_SMALL_PACKETS == 0x8000,
              "netSmallPackets[0x100] is 0x8000 B in the retail image");

static_assert(offsetof(NetPacket, mNextPkt) == 0, "retail +0");
static_assert(offsetof(NetPacket, mPrevPkt) == 2, "retail +2");
static_assert(offsetof(NetPacket, mCurIndex) == 4, "retail +4 (0x5d92be)");
static_assert(offsetof(NetPacket, mMaxIndex) == 6, "retail +6 (0x5d92c2)");
static_assert(offsetof(NetPacket, mCommIndex) == 8, "retail +8 (0x5b2f19 movsx)");
static_assert(offsetof(NetPacket, mDataIndex) == 9, "retail +9 (0x5b2f72)");
static_assert(offsetof(NetPacket, mSeqNo) == 10, "retail +10");
static_assert(offsetof(NetPacket, mData) == 12, "retail +0xc (0x5b2f75/0x5b2f81)");

static_assert(sizeof(NetPktGroup) == 28, "NetPktGroup 28 B (0x01ecb2a0 -> 0x01ecb9a0 = 64 x 28)");
static_assert(offsetof(NetPktGroup, isSmall) == 0, "retail +0");
static_assert(offsetof(NetPktGroup, firstPkt) == 4, "retail +4");
static_assert(offsetof(NetPktGroup, lastPkt) == 8, "retail +8 (0x5d92b5)");
static_assert(offsetof(NetPktGroup, pktCount) == 12, "retail +0xc (0x5d928c imul 0x3e6 = 998)");
static_assert(offsetof(NetPktGroup, pktPtr) == 16, "retail +0x10 (0x5d9282)");
static_assert(offsetof(NetPktGroup, curBit) == 20, "retail +0x14");
static_assert(offsetof(NetPktGroup, pktBits) == 24, "retail +0x18");

static_assert(sizeof(NetPktGroupOffset) == 12, "3 x int");

static_assert(sizeof(NetComm::PktHeader) == 8, "retail copies it with two DWORD stores (0x5b2f75/0x5b2f81)");
static_assert(offsetof(NetComm::PktHeader, group) == 0, "retail +0");
static_assert(offsetof(NetComm::PktHeader, type) == 2, "retail +2");
static_assert(offsetof(NetComm::PktHeader, src) == 3, "retail +3");
static_assert(offsetof(NetComm::PktHeader, idx) == 4, "retail +4");
static_assert(offsetof(NetComm::PktHeader, count) == 5, "retail +5");
static_assert(offsetof(NetComm::PktHeader, compressed) == 6, "retail +6");

static_assert(sizeof(NG_ChatMsg) == 296, "retail: push 0x128 in 0x005d13c0");
static_assert(offsetof(NG_ChatMsg, player_id) == 0, "retail +0");
static_assert(offsetof(NG_ChatMsg, flag) == 4, "retail +4");
static_assert(offsetof(NG_ChatMsg, mask) == 8, "retail +8 (u64)");
static_assert(offsetof(NG_ChatMsg, code) == 16, "retail +0x10");
static_assert(offsetof(NG_ChatMsg, msg) == 20, "retail +0x14 (length = 2*len + 22)");
static_assert(offsetof(NG_ChatMsg, mNode) == 276, "retail +0x114");

static_assert(sizeof(NetAddr) == 20, "retail ctor 0x005d46a0 touches 0..0x13");
static_assert(offsetof(NetAddr, mGalaxyId) == 0, "retail +0");
static_assert(offsetof(NetAddr, hasPriv) == 8, "retail +8");
static_assert(offsetof(NetAddr, privAddr) == 12, "retail +0xc");
static_assert(offsetof(NetAddr, privPort) == 16, "retail +0x10");

static_assert(sizeof(NetSocketPeerRecord) == 24, "retail GetAddr/SetAddr: sockaddr_in at +8");
static_assert(offsetof(NetSocketPeerRecord, mGalaxyId) == 0, "retail +0");
static_assert(offsetof(NetSocketPeerRecord, mSocketAddress) == 8, "retail +8 (0x61856e)");

static_assert(sizeof(NetKey) == 8, "id + key, both 4 B");
static_assert(sizeof(unsigned __int64) == 8, "8 raw bytes on the wire");
static_assert(sizeof(wchar_t) == 2, "the chat text is UTF-16 (-fshort-wchar)");
