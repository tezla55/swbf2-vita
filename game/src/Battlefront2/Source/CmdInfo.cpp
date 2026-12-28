#include "CmdInfo.h"
#include "CommandPost.h"
#include "GameObject.h"

CmdInfo::CmdInfo()
{
    mWhat = 0;
    mWho = 0;
    mOwner = 0;
    mPos = PblVector3(0, 0, 0);
    mWhoCommandPost = 0;
    mParam = 0;
    mFlag = 0;
}

CmdInfo::CmdInfo(int iWhat, PblHandle<GameObject> who, const PblVector3& pos, PblHandle<GameObject> owner)
{
    mWhat = iWhat;
    mWho = who;
    mOwner = owner;
    mWhoCommandPost = 0;
    mPos = pos;
    mParam = 0;
    mChr = 0;
    mFlag = 0;
}

CmdInfo::CmdInfo(int iWhat, ConstCommandPostHandle post)
{
    mWho = 0;
    mOwner = 0;
    mWhat = iWhat;
    mPos = PblVector3(0, 0, 0);
    mParam = 0;
    mChr = 0;
    mFlag = 0;
    mWhoCommandPost = const_cast<CommandPost*>((const CommandPost*)post);
}

CmdInfo::CmdInfo(const CmdInfo& other)
{
    mWhat = other.mWhat;
    mWho = other.mWho;
    mOwner = other.mOwner;
    mWhoCommandPost = other.mWhoCommandPost;
    mPos = other.mPos;
    mParam = other.mParam;
    mChr = other.mChr;
    mFlag = other.mFlag;
}

CmdInfo::~CmdInfo()
{
}

CmdInfo& CmdInfo::operator=(const CmdInfo& other)
{
    mWhat = other.mWhat;
    mWho = other.mWho;
    mOwner = other.mOwner;
    mWhoCommandPost = other.mWhoCommandPost;
    mPos = other.mPos;
    mParam = other.mParam;
    mChr = other.mChr;
    mFlag = other.mFlag;
    return *this;
}
