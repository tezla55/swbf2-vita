#include <d3dx9math.h>
#include "NetState.h"

#include "EntityDroid.h"
#include "EntityBuildingArmed.h"
#include "EntityBuildingArmedDynamic.h"
#include "FlagItem.h"
#include "GameModel.h"
#include "PowerupStation.h"
#include "CommandBuilding.h"
#include "CommandPost.h"
#include "CommandBuildingArmed.h"
#include "CommandBuildingAnimatedArmed.h"
#include "CommandHover.h"
#include "CommandWalker.h"
#include "Asteroid.h"
#include "EntityBuildingAnimatedArmed.h"
#include "EntityHologram.h"
#include "NetStateViews.h"
#include "EntityLight.h"
#include "LightBeam.h"
#include "FLEffect.h"
#include "PebbleFL/Common/PblRandom.h"
#include "RedEngineFL/Util/RedRegion.h"
#include "EntityDroideka.h"
#include "EntityCarrier.h"
#include "EntityHover.h"
#include "EntitySoldier.h"
#include "EntityWalker.h"
#include "WalkerLegPair.h"
#include "MountedTurret.h"
#include "RedEngineFL/Graphics/RedPose.h"
#include "PowerupItem.h"
#include "NetGame.h"
#include "PebbleFL/Common/PblAngle.h"
#include "NetPredict.h"
#include "CollisionManager.h"
#include "TeamManager.h"
#include "Team.h"
#include "AILowLevel.h"
#include "PlayerController.h"
#include "UnitController.h"
#include "FirstPerson.h"
#include "MedalsMgr.h"
#include "TargetManager.h"
#include "Tracker.h"
#include "EntityMine.h"
#include "StickInfo.h"
#include "EntityTrap.h"
#include "EntityRemoteTerminal.h"
#include "ProceduralAnimation.h"
#include "EntityPath.h"
#include "EntityPathFollower.h"
#include "WeaponGrapplingHook.h"
#include "WeaponCannonInstance.h"

#include <float.h>
#include <math.h>
#include <string.h>
#include "EntityProp.h"

PblMatrix DirectionMatrix(const PblVector3& direction, const PblVector3& up,
                          const PblVector3& position);

int netLOD;

class QuatConvert : public ConvertValues
{
public:
    float GetMin() const { return -1.0f; }
    float GetMax() const { return 1.0f; }
    int GetBits() const { return 13; }
};
class UnitConvert : public ConvertValues
{
public:
    float GetMin() const { return -1.0f; }
    float GetMax() const { return 1.0f; }
    int GetBits() const { return netLOD == 1 ? 32 : 11; }
};
class PositionXZConvert : public ConvertValues
{
public:
    float GetMin() const { return -10240.0f; }
    float GetMax() const { return 10240.0f; }
    int GetBits() const { return netLOD == 1 ? 32 : 21; }
};
class PositionYConvert : public ConvertValues
{
public:
    float GetMin() const { return -1024.0f; }
    float GetMax() const { return 1024.0f; }
    int GetBits() const { return netLOD == 1 ? 32 : 21; }
};

class SwitchConvert : public ConvertValues
{
public:
    float GetMin() const { return -1.0f; }
    float GetMax() const { return 1.0f; }
    int GetBits() const { return 4; }
};
class ThrustConvert : public ConvertValues
{
public:
    float GetMin() const { return -1.0f; }
    float GetMax() const { return 1.0f; }
    int GetBits() const { return netLOD == 1 ? 32 : 7; }
};
class AngleConvert : public ConvertValues
{
public:
    float GetMin() const { return -3.1415927410125732f; }
    float GetMax() const { return 3.1415927410125732f; }
    int GetBits() const { return netLOD == 1 ? 32 : 9; }
};
class JetFuelConvert : public ConvertValues
{
public:
    float GetMin() const { return 0.0f; }
    float GetMax() const { return 1.0f; }
    int GetBits() const { return 11; }
};

static QuatConvert quatConvert;

static UnitConvert unitConvert;

static PositionXZConvert positionXZConvert;

static PositionYConvert positionYConvert;

static SwitchConvert switchConvert;

static ThrustConvert thrustConvert;

static AngleConvert angleConvert;

static JetFuelConvert jetFuelConvert;

int lastNetLOD;

void WriteMatrix(NetPktGroup& group, const PblMatrix& matrix);
void ReadMatrix(NetPktGroup& group, PblMatrix& matrix);
void AddNetCollision(CollisionObject* object);
void WriteVelocity(NetPktGroup& group, const PblVector3& value, float maxSpeed, int bits);
void ReadVelocity(NetPktGroup& group, PblVector3& value, float maxSpeed, int bits);
void WriteUnitVector(NetPktGroup& group, const PblVector3& value);
void ReadUnitVector(NetPktGroup& group, PblVector3& value);
void WriteCharacter(NetPktGroup& group, const Character* pCharacter);
Character* ReadCharacter(NetPktGroup& group);
static void WritePilots(NetPktGroup& group, GameObject* owner);
int ComputeNetLOD(const PblVector3& position, int playerId);
static void ReadPilots(NetPktGroup& group, GameObject* owner);
bool IsNeverDies(EntityType type);
void CheckReadAlign(NetPktGroup& group);
extern int gDebugCount;
extern PblVector3 gVectorZero;

void BeginNetLOD()
{
    netLOD = 0;
    lastNetLOD = 0;
}

void WriteTeam(NetPktGroup& group, Team* pTeam)
{
    group.WriteBits(pTeam ? pTeam->GetNumber() : 7, 3);
}

Team* ReadTeam(NetPktGroup& group)
{
    unsigned int index;
    group.ReadBits(index, 3);
    return index == 7 ? 0 : Team::sTeams[index];
}

void WriteString(NetPktGroup& group, const char* text, unsigned int capacity)
{
    unsigned int length = (unsigned int)strlen(text);
    if (length >= capacity)
    {
        length = capacity - 1;
    }
    group.WriteBits(length, 8);
    for (unsigned int i = 0; i < length; ++i)
    {
        group.WriteBits(text[i], 8);
    }
}

void ReadString(NetPktGroup& group, char* text, unsigned int capacity)
{
    unsigned int length;
    group.ReadBits(length, 8);
    for (unsigned int i = 0; i < length; ++i)
    {
        unsigned int value;
        group.ReadBits(value, 8);
        if (i < capacity)
        {
            text[i] = (char)value;
        }
    }
    text[capacity - 1] = 0;
    if (length < capacity - 1)
    {
        text[length] = 0;
    }
}

int SetNetLOD(int precision)
{
    const int oldPrecision = netLOD;
    netLOD = precision;
    return oldPrecision;
}

void WriteNetLOD(NetPktGroup& group)
{
    if (netLOD == lastNetLOD)
    {
        group.WriteBits(1, 1);
        return;
    }
    group.WriteBits(0, 1);
    group.WriteBits(netLOD, 2);
    lastNetLOD = netLOD;
}

void ReadNetLOD(NetPktGroup& group)
{
    unsigned int unchanged;
    group.ReadBits(unchanged, 1);
    if (!unchanged)
    {
        group.ReadBits(reinterpret_cast<unsigned int&>(lastNetLOD), 2);
    }
    SetNetLOD(lastNetLOD);
}

void NetTrigger::Write(NetPktGroup& group)
{
    group.WriteBits(_ActionStateToNetworkState(m_uiActionState), 4);
    if (m_uiActionState == ACTIONSTATE_CLEAR_UNTIL_PRESS)
    {
        group.WriteBits(m_uiTimerNet, 5);
    }
    else if (m_uiActionState == ACTIONSTATE_CLEAR && !m_uiTimerNet)
    {
        group.WriteBits(1, 5);
    }
    else
    {
        group.WriteBits(m_uiTimerNet, 5);
    }
}

void NetTrigger::Read(NetPktGroup& group)
{
    unsigned int uiCode;
    group.ReadBits(uiCode, 4);
    m_uiActionState = _NetworkStateToActionState(uiCode);
    unsigned int uiTimerNet;
    group.ReadBits(uiTimerNet, 5);
    m_uiTimerNet = uiTimerNet;
    if (m_uiTimerNet)
    {
        m_uiTimer += 0x8000;
    }
    else if (m_uiActionState == ACTIONSTATE_CLEAR)
    {
        m_uiActionState = ACTIONSTATE_CLEAR_UNTIL_PRESS;
    }
}

void WriteTrigger(NetPktGroup& group, Trigger* pTrigger)
{
    static_cast<NetTrigger*>(pTrigger)->Write(group);
}

void ReadTrigger(NetPktGroup& group, Trigger* pTrigger)
{
    static_cast<NetTrigger*>(pTrigger)->Read(group);
}

void WriteUnitScalar(NetPktGroup& group, float value)
{
    WriteFixed(unitConvert, group, value);
}

void ReadUnitScalar(NetPktGroup& group, float& value)
{
    ReadFixed(unitConvert, group, value);
}

void WriteCosSin(NetPktGroup& group, PblAngle& angle)
{
    WriteFixed(unitConvert, group, angle.GetCos());
    WriteFixed(unitConvert, group, angle.GetSin());
}

void ReadCosSin(NetPktGroup& group, PblAngle& angle)
{
    float x;
    float y;
    ReadFixed(unitConvert, group, x);
    ReadFixed(unitConvert, group, y);
    const float lengthSquared = x * x + y * y;
    float half = (3.0f - lengthSquared) * 0.5f;
    const float scale = (3.0f - half * lengthSquared * half) * (half * 0.5f);
    angle.mCos = scale * x;
    angle.mSin = scale * y;
}

void WriteWeapon(NetPktGroup& group, Weapon* pObject)
{
    if (pObject)
    {
        group.WriteBits(1, 1);
        pObject->Write(group);
    }
    else
    {
        group.WriteBits(0, 1);
    }
}

void ReadWeapon(NetPktGroup& group, Weapon* pObject)
{
    unsigned int present;
    group.ReadBits(present, 1);
    if (!present)
    {
        return;
    }
    pObject->Read(group);
}

void WriteThrust(NetPktGroup& group, float value)
{
    WriteFixed(thrustConvert, group, value);
}

void ReadThrust(NetPktGroup& group, float& value)
{
    ReadFixed(thrustConvert, group, value);
}

void WriteAngle(NetPktGroup& group, float value)
{
    WriteFixed(angleConvert, group, value);
}

void ReadAngle(NetPktGroup& group, float& value)
{
    ReadFixed(angleConvert, group, value);
}

void WalkerLegPair::Write(NetPktGroup& group)
{
    group.WriteBits(mFootContact[0], 1);
    group.WriteBits(mFootContact[1], 1);
    group.WriteBits(mIdleBlendFoot, 2);
    WriteUnitScalar(group, mLastIdleBlend);
}

void WalkerLegPair::Read(NetPktGroup& group)
{
    unsigned int value;
    group.ReadBits(value, 1);
    mFootContact[0] = value != 0;
    group.ReadBits(value, 1);
    mFootContact[1] = value != 0;
    group.ReadBits(value, 2);
    mIdleBlendFoot = (WalkerLegPair::eFoot)value;
    ReadUnitScalar(group, mLastIdleBlend);
}

void WalkerBlend::Write(NetPktGroup& group)
{
    group.WriteFixed(mTime, 0.0f, 10.0f, 24);
    group.WriteBits(mCount, 2);
    for (int i = 0; i < mCount; ++i)
    {
        WriteUnitScalar(group, mUnits[i]->mWeight);
    }
}

void WalkerBlend::Skip(NetPktGroup& group)
{
    float time;
    group.ReadFixed(time, 0.0f, 10.0f, 24);
    unsigned int count;
    group.ReadBits(count, 2);
    mCount = count;
    for (int i = 0; i < mCount; ++i)
    {
        ReadUnitScalar(group, mUnits[i]->mWeight);
    }
}

void WalkerBlend::Read(NetPktGroup& group)
{
    float time;
    group.ReadFixed(time, 0.0f, 10.0f, 24);
    unsigned int count;
    group.ReadBits(count, 2);
    mCount = count;
    for (int i = 0; i < mCount; ++i)
    {
        ReadUnitScalar(group, mUnits[i]->mWeight);
    }
    Update(m_bReversed ? mTimeTotal - time : time);
    for (int i = 0; i < mCount; ++i)
    {
        ZephyrPoseDyn<64>& pose = mUnits[i]->mPose;
        ZephyrTransform transform;
        pose.GetJointTransform(transform, 0);
        pose.m_kRootTrans = transform.kTrans;
    }
}

void EntityWalker::Move(const PblMatrix& matrix)
{
    GameObject& object = *(GameObject*)this;
    object.SetMatrix(matrix);
    RedSceneObject* scene = &object;
    scene->Deactivate();
    scene->Activate();
}

void EntityDroid::Move(const PblMatrix& matrix)
{
    GameObject& object = *(GameObject*)this;
    object.SetMatrix(matrix);
    RedSceneObject* scene = &object;
    scene->Deactivate();
    scene->Activate();
}

void EntityHover::Move(const PblMatrix& matrix)
{
    GameObject& object = *(GameObject*)this;
    object.SetMatrix(matrix);
    RedSceneObject* scene = &object;
    scene->Deactivate();
    scene->Activate();
}

void Aimer::Read(NetPktGroup&)
{
    Aimer& aimer = *this;
    aimer.DeactivateThread();
    aimer.ActivateThread(-20 - aimer.mClass->mHierarchyLevel, PER_TURN);
}

static void AddSendPilots(void (*send)(GameObject*, int), GameObject* owner, int depth)
{
    for (PblList<Controllable>::Itor it(owner->GetControllableList()); it; ++it)
    {
        Controllable& control = *it;
        const PilotType type = control.GetPilotType();
        if (type == PILOT_NONE || type == PILOT_SELF)
        {
            continue;
        }
        Controllable* pPilot = control.GetPilot();
        if (pPilot)
        {
            send(static_cast<Trackable*>(pPilot)->GetGameObject(), depth);
        }
        if (control.GetPlayerId() == NetGame::GetCurDst() && control.mCtrl)
        {
            if (control.mReticuleTarget[0])
            {
                send(const_cast<GameObject*>((const GameObject*)control.mReticuleTarget[0]), depth + 1);
            }
        }
    }
}

void Asteroid::WriteObject(NetPktGroup& group, NetObjState*)
{
    WriteMatrix(group, GetMatrix());
}

void Asteroid::Move(const PblMatrix& matrix)
{
    SetMatrix(matrix);
    Deactivate();
    Activate();
}

void Asteroid::ReadObject(NetPktGroup& group, NetObjState*)
{
    PblMatrix matrix;
    ReadMatrix(group, matrix);
    Move(matrix);
    const PblVector3& position = GetPosition();
    memcpy(&mLastPosition, &position, sizeof(position));
}

void CommandBuilding::WriteObject(NetPktGroup& group, NetObjState*)
{
    if (mMaxHealth < FLT_MAX)
    {
        group.WriteFixed(mCurHealth, 0.0f, mMaxHealth, 11);
    }
    group.WriteBits(mIsAlive, 1);
    if (mHealthTypeForLockOn == 8)
    {
        group.WriteBits(0, 1);
    }
    else
    {
        group.WriteBits(1, 1);
        group.WriteBits(mHealthTypeForLockOn, 3);
    }
    group.WriteBits(mIsShielded, 1);
    group.WriteBits(mState, 2);
}

void PowerupStation::WriteObject(NetPktGroup& group, NetObjState*)
{
    group.WriteBits(mState, 2);
    group.WriteFixed(mCurHealth, 0.0f, mMaxHealth, 11);
    group.WriteBits(mIsAlive, 1);
    if (mState == STATE_ALIVE)
    {
        group.WriteFixed(mPowerupTimer, -0.1f, mClass->mPowerupDelay, 8);
    }
}

void PowerupStation::ReadObject(NetPktGroup& group, NetObjState*)
{
    unsigned int value;
    group.ReadBits(value, 2);
    const int state = value;
    float health;
    group.ReadFixed(health, 0.0f, mMaxHealth, 11);
    SetCurHealth(health, true, 0);
    group.ReadBits(value, 1);
    mIsAlive = value;
    if (state != mState)
    {
        if (state == STATE_ALIVE)
        {
            static_cast<Damageable*>(this)->Respawn();
        }
        else if (state == STATE_DEAD)
        {
            static_cast<Damageable*>(this)->Kill();
        }
    }
    if (mState == STATE_ALIVE)
    {
        group.ReadFixed(mPowerupTimer, -0.1f, mClass->mPowerupDelay, 8);
    }
}

void FlagItem::WriteCreate(NetPktGroup& group)
{
    group.WriteBits(mDroppedModel ? mDroppedModel->_uiNameHash : 0, 32);
    group.WriteBits(mCarriedModel ? mCarriedModel->_uiNameHash : 0, 32);
    group.Write(mAllowTeamPickup != 0);
    group.Write(mAllowAIPickup != 0);
    group.WriteBits(mHomeRegionId, 32);
}

void FlagItem::ReadCreate(NetPktGroup& group)
{
    unsigned int value;
    group.ReadBits(value, 32);
    mDroppedModel = value ? const_cast<GameModel*>(GameModel::Find(value)) : 0;
    group.ReadBits(value, 32);
    mCarriedModel = value ? const_cast<GameModel*>(GameModel::Find(value)) : 0;
    group.Read(mAllowTeamPickup);
    group.Read(mAllowAIPickup);
    group.ReadBits(mHomeRegionId, 32);
    mHomeRegion = RedRegion::Find(mHomeRegionId);
}

void FlagItem::WriteObject(NetPktGroup& group, NetObjState*)
{
    WriteMatrix(group, GetMatrix());
    group.Write(mStationary != 0);
    if (!mStationary)
    {
        WriteVelocity(group, mVelocity, 5120.0f, -1);
    }
    if (mLifeTimer < FLT_MAX)
    {
        group.WriteBits(1, 1);
        group.WriteFixed(mLifeTimer, -1.0f, mClass->mLifeSpan, 8);
    }
    else
    {
        group.WriteBits(0, 1);
    }
    WriteCharacter(group, mOwner);
    group.Write(mMoved != 0);
}

void FlagItem::ReadObject(NetPktGroup& group, NetObjState*)
{
    PblMatrix matrix;
    ReadMatrix(group, matrix);
    SetMatrix(matrix);
    memcpy(&mLastPosition, &GetPosition(), sizeof(PblVector3));
    unsigned int value;
    group.Read(mStationary);
    if (mStationary)
    {
        mVelocity = gVectorZero;
        CollisionManager::DeactivateItem(this);
    }
    else
    {
        ReadVelocity(group, mVelocity, 5120.0f, -1);
    }
    group.ReadBits(value, 1);
    if (value)
    {
        group.ReadFixed(mLifeTimer, -1.0f, mClass->mLifeSpan, 8);
    }
    else if (mLifeTimer != FLT_MAX)
    {
        ResetFlag();
    }
    Character* carrier = ReadCharacter(group);
    if (carrier != mOwner)
    {
        if (!carrier || mOwner)
        {
            ClearCarrierFlagItem();
        }
        mOwner = carrier;
        if (carrier)
        {
            carrier->mCarriedFlagPtr = this;
            if (mCarriedModel)
            {
                SetModel(mCarriedModel);
            }
            else
            {
                Deactivate();
            }
            if (IsInCollisionList())
            {
                RemoveFromCollisionManager();
            }
            if (m_pLight)
            {
                m_pLight->TurnOff();
            }
        }
        else
        {
            if (!IsInCollisionList())
            {
                RemoveFromCollisionManager();
                AddItemToCollisionManager();
            }
            if (mCarriedModel)
            {
                SetModel(mDroppedModel);
            }
            else
            {
                Activate();
            }
            if (m_pLight)
            {
                m_pLight->TurnOn();
            }
        }
    }
    group.Read(mMoved);
}

void EntityBuildingArmed::WriteObject(NetPktGroup& group, NetObjState*)
{
    group.WriteBits(mState, 2);
    group.WriteFixed(mCurHealth, 0.0f, mMaxHealth, 11);
    group.WriteBits(mIsAlive, 1);
    if (mHealthTypeForLockOn == 8)
    {
        group.WriteBits(0, 1);
    }
    else
    {
        group.WriteBits(1, 1);
        group.WriteBits(mHealthTypeForLockOn, 3);
    }
    if (mState == EntityBuilding::STATE_UNBUILT)
    {
        return;
    }
    WritePilots(group, this);
    for (int i = 0; i < mNumTurrets; ++i)
    {
        mTurret[i]->Write(group);
    }
    if (mMaxShield > 0.0f)
    {
        group.WriteFixed(mCurShield, 0.0f, mMaxShield, 11);
        group.WriteBits(mIsShielded, 1);
        const bool writeAddShield = (PblRandom::_Global.GetInt() & 3) == 0;
        group.Write(writeAddShield);
        if (writeAddShield)
        {
            const bool zero = mAddShield == 0.0f;
            group.Write(zero);
            if (!zero)
            {
                group.WriteFixed(mAddShield, 0.0f, mMaxShield, 11);
            }
        }
    }
}

void EntityBuildingArmed::ReadObject(NetPktGroup& group, NetObjState*)
{
    unsigned int value;
    group.ReadBits(value, 2);
    const EntityBuilding::STATE state = static_cast<EntityBuilding::STATE>(value);
    float health;
    group.ReadFixed(health, 0.0f, mMaxHealth, 11);
    SetCurHealth(health, true, 0);
    group.ReadBits(value, 1);
    mIsAlive = value;
    bool hasHealthType;
    group.Read(hasHealthType);
    if (hasHealthType)
    {
        group.ReadBits(value, 3);
        mHealthTypeForLockOn = value;
    }
    else
    {
        mHealthTypeForLockOn = 8;
    }
    if (state != EntityBuilding::STATE_UNBUILT)
    {
        ReadPilots(group, this);
        for (int i = 0; i < mNumTurrets; ++i)
        {
            mTurret[i]->Read(group);
        }
        if (state != mState)
        {
            switch (state)
            {
            case EntityBuilding::STATE_ALIVE:
                static_cast<Damageable*>(this)->Respawn();
                break;
            case EntityBuilding::STATE_DEAD:
            case EntityBuilding::STATE_UNBUILT:
                static_cast<Damageable*>(this)->Kill();
                break;
            }
        }
        if (mMaxShield > 0.0f)
        {
            group.ReadFixed(mCurShield, 0.0f, mMaxShield, 11);
            group.ReadBits(value, 1);
            mIsShielded = value;
            bool shieldChanged;
            group.Read(shieldChanged);
            if (shieldChanged)
            {
                bool shieldZero;
                group.Read(shieldZero);
                if (shieldZero)
                {
                    mAddShield = 0.0f;
                }
                else
                {
                    group.ReadFixed(mAddShield, 0.0f, mMaxShield, 11);
                }
            }
        }
    }
    else if (mState != EntityBuilding::STATE_UNBUILT)
    {
        static_cast<Damageable*>(this)->Kill();
    }
}

void EntityBuildingAnimatedArmed::WriteObject(NetPktGroup& group, NetObjState*)
{
    group.WriteFixed(mCurHealth, 0.0f, mMaxHealth, 11);
    group.WriteBits(mIsAlive, 1);
    if (mHealthTypeForLockOn == 8)
    {
        group.WriteBits(0, 1);
    }
    else
    {
        group.WriteBits(1, 1);
        group.WriteBits(mHealthTypeForLockOn, 3);
    }
    if (mMaxShield > 0.0f)
    {
        group.WriteFixed(mCurShield, 0.0f, mMaxShield, 11);
        group.WriteBits(mIsShielded, 1);
    }
    for (int i = 0; i < mNumTurrets; ++i)
    {
        MountedTurret* turret = mTurret[i];
        Character* character;
        Controllable* pilot = turret->GetPilot();
        if (pilot)
        {
            GameObject* pilotObject = static_cast<Trackable*>(pilot)->GetGameObject();
            character = pilot->mCharacter;
            AddSendLate(pilotObject, this);
        }
        else
        {
            character = 0;
        }
        WriteCharacter(group, character);
        turret->Write(group);
    }
}

void EntityBuildingAnimatedArmed::ReadObject(NetPktGroup& group, NetObjState*)
{
    float health;
    group.ReadFixed(health, 0.0f, mMaxHealth, 11);
    SetCurHealth(health, true, 0);
    unsigned int value;
    group.ReadBits(value, 1);
    mIsAlive = value;
    bool hasHealthType;
    group.Read(hasHealthType);
    if (hasHealthType)
    {
        group.ReadBits(value, 3);
        mHealthTypeForLockOn = value;
    }
    else
    {
        mHealthTypeForLockOn = 8;
    }
    if (mMaxShield > 0.0f)
    {
        group.ReadFixed(mCurShield, 0.0f, mMaxShield, 11);
        group.ReadBits(value, 1);
        mIsShielded = value;
    }
    for (int i = 0; i < mNumTurrets; ++i)
    {
        MountedTurret* turret = mTurret[i];
        Character* character = ReadCharacter(group);
        if (character)
        {
            Controllable* oldPilot = turret->GetPilot();
            Controllable* newPilot = character->GetUnit();
            if (oldPilot != newPilot)
            {
                if (oldPilot)
                {
                    turret->SetPilot(0);
                }
                turret->SetPilot(newPilot);
                if (turret->GetPilotType() == PILOT_REMOTE)
                {
                    character->SetRemote(turret);
                }
                else if (turret->GetPilotType() == PILOT_VEHICLE)
                {
                    character->SetVehicle(turret);
                }
            }
        }
        else if (turret->GetPilot())
        {
            turret->SetPilot(0);
        }
        turret->Read(group);
    }
}

void EntityFlyer::AddSends(void (*send)(GameObject*, int), int depth)
{
    if (mPilot)
    {
        send(static_cast<Trackable*>(mPilot)->GetGameObject(), depth);
    }
    AddSendPilots(send, this, depth);
    if (GetPlayerId() != NetGame::GetCurDst() || !mCtrl)
    {
        return;
    }
    if (mReticuleTarget[0])
    {
        send(const_cast<GameObject*>((const GameObject*)mReticuleTarget[0]), depth + 1);
    }
    if (mTargetLockedObj)
    {
        send(mTargetLockedObj, depth + 1);
    }
}

void EntityBuildingAnimatedArmed::AddSends(void (*send)(GameObject*, int), int depth)
{
    AddSendPilots(send, this, depth);
}

void EntityBuildingArmed::AddSends(void (*send)(GameObject*, int), int depth)
{
    AddSendPilots(send, this, depth);
}

void EntityBuildingArmedDynamic::AddSends(void (*send)(GameObject*, int), int depth)
{
    EntityBuildingArmed::AddSends(send, depth);
}

void EntityWalker::AddSends(void (*send)(GameObject*, int), int depth)
{
    if (mPilot)
    {
        Trackable* pTrackable = static_cast<Trackable*>(mPilot);
        send(pTrackable->GetGameObject(), depth);
    }
    AddSendPilots(send, this, depth);
}

void EntityWalker::WriteObject(NetPktGroup& group, NetObjState*)
{
    const int clientId = NetGame::GetCurDst();
    if (clientId == 1)
    {
        ++gDebugCount;
    }
    const PblMatrix& matrix = GetMatrix();
    if (!NetGame::IsFullState())
    {
        SetNetLOD(ComputeNetLOD(matrix.GetTranslation(), mPlayerId));
        WriteNetLOD(group);
    }
    WriteMatrix(group, matrix);
    WriteVelocity(group, mVelocity, 5120.0f, -1);
    mEnergyBar.Write(group);
    MarkWriteAlign(group);
    group.WriteBits(mDirection, 2);
    group.WriteBits(mState, 4);
    mBlend->Write(group);
    for (int i = 0; i < mLegPairCount; ++i)
    {
        mLegPairs[i]->mBlend->Write(group);
    }
    WriteAngle(group, mTotalTurn);
    WriteCosSin(group, mTurnOffset);
    WriteCosSin(group, mPitchOffset);
    WriteCosSin(group, mRollOffset);
    MarkWriteAlign(group);
    for (int i = 0; i < mLegPairCount; ++i)
    {
        mLegPairs[i]->Write(group);
    }
    MarkWriteAlign(group);
    WriteThrust(group, mControlMove);
    WriteThrust(group, mControlStrafe);
    WriteThrust(group, mControlTurn);
    WriteThrust(group, mControlPitch);
    group.WriteFixed(mCurHealth, 0.0f, mMaxHealth, 11);
    group.WriteBits(mIsAlive ? 1u : 0u, 1);
    if (mMaxShield > 0.0f)
    {
        group.WriteFixed(mCurShield, 0.0f, mMaxShield, 11);
        group.WriteBits(mIsShielded ? 1u : 0u, 1);
    }
    group.WriteBits(mIsDead ? 1u : 0u, 1);
    group.WriteBits(reinterpret_cast<const unsigned int&>(mPitchValue), 32);
    group.WriteBits(reinterpret_cast<const unsigned int&>(mYawValue), 32);
    group.WriteBits(reinterpret_cast<const unsigned int&>(mLegAngle), 32);
    WritePilots(group, this);
    if (mPlayerId >= 0)
    {
        WriteThrust(group, mTurnBuildup);
        group.Write(mTargetInfo.mIsAiming);
        if (mTargetLockedObj &&
            (IsNeverDies(mTargetLockedObj->GetEntityType()) ||
             GetUniqObjectId(mTargetLockedObj) != 63))
        {
            group.WriteBits(1, 1);
            WriteObjectPtr(group, mTargetLockedObj);
        }
        else
        {
            group.WriteBits(0, 1);
        }
        if (NetGame::IsFullState() || NetGame::IsLocalTo(clientId, mPlayerId))
        {
            WriteTrigger(group, &mControlSprint);
            WriteTrigger(group, &mControlThrustFwd);
            if (mWeapon[0])
            {
                WriteWeapon(group, mWeapon[0]);
            }
            if (mWeapon[1])
            {
                WriteWeapon(group, mWeapon[1]);
            }
            if (mCharacter)
            {
                mCharacter->Write(group);
            }
        }
    }
    for (int i = 0; i < mNumTurrets; ++i)
    {
        mTurret[i]->Write(group);
    }
    SetNetLOD(0);
}

void EntityWalker::ReadObject(NetPktGroup& group, NetObjState*)
{
    if (!NetGame::IsFullState())
    {
        ReadNetLOD(group);
    }
    PblMatrix matrix;
    ReadMatrix(group, matrix);
    Move(matrix);
    const PblVector3& position = GetPosition();
    memcpy(&mLastPosition, &position, sizeof(position));
    ReadVelocity(group, mVelocity, 5120.0f, -1);
    mVelocityNoGrav = mVelocity;
    mVelocityNoGrav.y = 0.0f;
    mEnergyBar.Read(group);
    CheckReadAlign(group);
    unsigned int bits;
    group.ReadBits(bits, 2);
    mDirection = (eDirection)bits;
    group.ReadBits(bits, 4);
    if ((int)bits != mState)
    {
        const float blendDuration = mClass->GetAnimationBlendDuration((eState)mState, (eState)bits);
        mState = bits;
        if (bits == Dead)
        {
            mClass->GetAnimation(Dying)->Setup(*mBlend, 0.0f, blendDuration, false, mDirection == Backward);
            mBlend->Update(mBlend->mTimeTotal);
            mBlend->Skip(group);
            for (int i = 0; i < mLegPairCount; ++i)
            {
                WalkerBlend& legBlend = *mLegPairs[i]->mBlend;
                mClass->GetAnimation(Dying)->Setup(legBlend, 0.0f, 0.0f, false, mDirection == Backward);
                legBlend.Update(legBlend.mTimeTotal);
                legBlend.Skip(group);
            }
        }
        else
        {
            mClass->GetAnimation(mState)->Setup(*mBlend, 0.0f, blendDuration, false, mDirection == Backward);
            mBlend->Read(group);
            for (int i = 0; i < mLegPairCount; ++i)
            {
                WalkerBlend& legBlend = *mLegPairs[i]->mBlend;
                mClass->GetAnimation(mState)->Setup(legBlend, 0.0f, 0.0f, false, mDirection == Backward);
                legBlend.Read(group);
            }
        }
    }
    else
    {
        eState animState = (eState)mState;
        if (animState == Dead)
        {
            animState = Dying;
        }
        mClass->GetAnimation(animState)->Setup(*mBlend, 0.0f, 0.0f, false, mDirection == Backward);
        mBlend->Read(group);
        for (int i = 0; i < mLegPairCount; ++i)
        {
            WalkerBlend& legBlend = *mLegPairs[i]->mBlend;
            mClass->GetAnimation(animState)->Setup(legBlend, 0.0f, 0.0f, false, mDirection == Backward);
            legBlend.Read(group);
        }
    }
    ReadAngle(group, mTotalTurn);
    ReadCosSin(group, mTurnOffset);
    ReadCosSin(group, mPitchOffset);
    ReadCosSin(group, mRollOffset);
    CheckReadAlign(group);
    for (int i = 0; i < mLegPairCount; ++i)
    {
        mLegPairs[i]->Read(group);
    }
    BuildWorldMatrices();
    CheckReadAlign(group);
    float fVal;
    ReadThrust(group, fVal);
    SetThrust(fVal);
    ReadThrust(group, fVal);
    SetStrafe(fVal);
    ReadThrust(group, fVal);
    SetTurn(fVal);
    ReadThrust(group, fVal);
    SetPitch(fVal);
    float health;
    group.ReadFixed(health, 0.0f, mMaxHealth, 11);
    SetCurHealth(health, true, 0);
    unsigned int value;
    group.ReadBits(value, 1);
    mIsAlive = value;
    if (mMaxShield > 0.0f)
    {
        group.ReadFixed(mCurShield, 0.0f, mMaxShield, 11);
        group.ReadBits(value, 1);
        mIsShielded = value;
    }
    bool dead;
    group.Read(dead);
    if (dead != (mIsDead != 0))
    {
        if (mIsDead)
        {
            RemoveFromCollisionManager();
            this->AddRigidToCollisionManager();
            for (int i = 0; i < mClass->mWeaponCount; ++i)
            {
                if (mWeapon[i])
                {
                    mWeapon[i]->ActivateThread(0, PER_FRAME);
                }
            }
        }
        else
        {
            Die();
        }
        mIsDead = dead;
    }
    group.ReadBits(*(unsigned int*)&mPitchValue, 32);
    group.ReadBits(*(unsigned int*)&mYawValue, 32);
    group.ReadBits(*(unsigned int*)&mLegAngle, 32);
    ReadPilots(group, this);
    if (mPlayerId >= 0)
    {
        ReadThrust(group, mTurnBuildup);
        group.Read(mTargetInfo.mIsAiming);
        bool hasTarget;
        group.Read(hasTarget);
        SetTargetLockedObj(hasTarget ? ReadObjectPtr(group) : 0);
        if (NetGame::IsFullState() || NetGame::GetJoystickIndex(mPlayerId) >= 0)
        {
            ReadTrigger(group, &mControlSprint);
            ReadTrigger(group, &mControlThrustFwd);
            if (mWeapon[0])
            {
                ReadWeapon(group, mWeapon[0]);
            }
            if (mWeapon[1])
            {
                ReadWeapon(group, mWeapon[1]);
            }
            if (mCharacter)
            {
                mCharacter->Read(group);
            }
        }
    }
    for (int i = 0; i < mNumTurrets; ++i)
    {
        mTurret[i]->Read(group);
    }
    SetNetLOD(0);
}

void EntityDroid::AddSends(void (*send)(GameObject*, int), int depth)
{
    if (mPilot)
    {
        Trackable* pTrackable = static_cast<Trackable*>(mPilot);
        send(pTrackable->GetGameObject(), depth);
    }
    AddSendPilots(send, this, depth);
}

void EntityDroid::WriteObject(NetPktGroup& group, NetObjState*)
{
    const int clientId = NetGame::GetCurDst();
    const PblMatrix& matrix = GetMatrix();
    if (!NetGame::IsFullState())
    {
        SetNetLOD(ComputeNetLOD(matrix.GetTranslation(), mPlayerId));
        WriteNetLOD(group);
    }
    WriteMatrix(group, matrix);
    WriteVelocity(group, mVelocity, 5120.0f, -1);
    WriteAngle(group, mPitchValue);
    group.Write(IsThreadActive());
    group.WriteBits(mTeam, 2);
    group.WriteBits(mPerceivedTeam, 2);
    WriteThrust(group, mControlMove);
    WriteThrust(group, mControlStrafe);
    WriteThrust(group, mControlTurn);
    WriteThrust(group, mControlPitch);
    group.WriteFixed(mCurHealth, 0.0f, mMaxHealth, 11);
    group.WriteBits(mIsAlive ? 1u : 0u, 1);
    if (mMaxShield > 0.0f)
    {
        group.WriteFixed(mCurShield, 0.0f, mMaxShield, 11);
        group.WriteBits(mIsShielded ? 1u : 0u, 1);
    }
    WritePilots(group, this);
    if (mPlayerId >= 0)
    {
        WriteThrust(group, mTurnBuildup);
        group.Write(mTargetInfo.mIsAiming);
        if (NetGame::IsFullState() || NetGame::IsLocalTo(clientId, mPlayerId))
        {
            if (mWeapon[0])
            {
                WriteWeapon(group, mWeapon[0]);
            }
            if (mWeapon[1])
            {
                WriteWeapon(group, mWeapon[1]);
            }
            if (mCharacter)
            {
                mCharacter->Write(group);
            }
        }
    }
    mEnergyBar.Write(group);
    group.WriteBits(mState, 2);
    group.WriteFixed(mKillTimer, 0.0f, 5.0f, 8);
    SetNetLOD(0);
}

void EntityDroid::ReadObject(NetPktGroup& group, NetObjState*)
{
    if (!NetGame::IsFullState())
    {
        ReadNetLOD(group);
    }
    PblMatrix matrix;
    ReadMatrix(group, matrix);
    Move(matrix);
    const PblVector3& position = GetPosition();
    memcpy(&mLastPosition, &position, sizeof(position));
    ReadVelocity(group, mVelocity, 5120.0f, -1);
    ReadAngle(group, mPitchValue);
    unsigned int value;
    bool packetActive;
    group.Read(packetActive);
    const bool active = IsThreadActive();
    if (!packetActive)
    {
        if (active)
        {
            DeactivatePhysics();
        }
    }
    else if (!active)
    {
        ActivatePhysics();
    }
    group.ReadBits(value, 2);
    SetTeam(value);
    group.ReadBits(value, 2);
    mPerceivedTeam = value;
    float fVal;
    ReadThrust(group, fVal);
    SetThrust(fVal);
    ReadThrust(group, fVal);
    SetStrafe(fVal);
    ReadThrust(group, fVal);
    SetTurn(fVal);
    ReadThrust(group, fVal);
    SetPitch(fVal);
    group.ReadFixed(mCurHealth, 0.0f, mMaxHealth, 11);
    group.ReadBits(value, 1);
    mIsAlive = value;
    if (mMaxShield > 0.0f)
    {
        group.ReadFixed(mCurShield, 0.0f, mMaxShield, 11);
        group.ReadBits(value, 1);
        mIsShielded = value;
    }
    ReadPilots(group, this);
    if (mPlayerId >= 0)
    {
        ReadThrust(group, mTurnBuildup);
        group.Read(mTargetInfo.mIsAiming);
        if (NetGame::IsFullState() || NetGame::GetJoystickIndex(mPlayerId) >= 0)
        {
            if (mWeapon[0])
            {
                ReadWeapon(group, mWeapon[0]);
            }
            if (mWeapon[1])
            {
                ReadWeapon(group, mWeapon[1]);
            }
            if (mCharacter)
            {
                mCharacter->Read(group);
            }
        }
    }
    mEnergyBar.Read(group);
    group.ReadBits(reinterpret_cast<unsigned int&>(mState), 2);
    group.ReadFixed(mKillTimer, 0.0f, 5.0f, 8);
    SetNetLOD(0);
}

void EntityHover::AddSends(void (*send)(GameObject*, int), int depth)
{
    if (mPilot)
    {
        Trackable* pTrackable = static_cast<Trackable*>(mPilot);
        send(pTrackable->GetGameObject(), depth);
    }
    AddSendPilots(send, this, depth);
}

void EntityHover::WriteObject(NetPktGroup& group, NetObjState*)
{
    const int clientId = NetGame::GetCurDst();
    const PblMatrix& matrix = GetMatrix();
    if (!NetGame::IsFullState())
    {
        SetNetLOD(ComputeNetLOD(matrix.GetTranslation(), mPlayerId));
        WriteNetLOD(group);
    }
    WriteMatrix(group, matrix);
    group.Write(mBoost);
    WriteVelocity(group, mVelocity, 5120.0f, -1);
    WriteVelocity(group, mOmega, 5120.0f, -1);
    mEnergyBar.Write(group);
    WriteAngle(group, mBankPitchAngle);
    WriteAngle(group, mBankRollAngle);
    WriteAngle(group, mPitchValue);
    WriteAngle(group, mYawValue);
    WriteThrust(group, mControlMove);
    WriteThrust(group, mControlStrafe);
    WriteThrust(group, mControlTurn);
    WriteThrust(group, mControlPitch);
    if (mClass->mJumpForce > 0.0f)
    {
        group.WriteFixed(mJumpTimer, 0.0f, mClass->mJumpTimeMax, 11);
        group.Write(mJumpMode);
    }
    group.WriteFixed(mCurHealth, 0.0f, mMaxHealth, 11);
    group.WriteBits(mIsAlive ? 1u : 0u, 1);
    if (mMaxShield > 0.0f)
    {
        group.WriteFixed(mCurShield, 0.0f, mMaxShield, 11);
        group.WriteBits(mIsShielded ? 1u : 0u, 1);
    }
    WritePilots(group, this);
    if (mPlayerId >= 0)
    {
        WriteThrust(group, mTurnBuildup);
        group.Write(mTargetInfo.mIsAiming);
        if (mTargetLockedObj &&
            (IsNeverDies(mTargetLockedObj->GetEntityType()) ||
             GetUniqObjectId(mTargetLockedObj) != 63))
        {
            group.WriteBits(1, 1);
            WriteObjectPtr(group, mTargetLockedObj);
        }
        else
        {
            group.WriteBits(0, 1);
        }
        if (NetGame::IsFullState() || NetGame::IsLocalTo(clientId, mPlayerId))
        {
            WriteTrigger(group, &mControlSprint);
            WriteTrigger(group, &mControlThrustFwd);
            if (mWeapon[0])
            {
                WriteWeapon(group, mWeapon[0]);
            }
            if (mWeapon[1])
            {
                WriteWeapon(group, mWeapon[1]);
            }
            if (mCharacter)
            {
                mCharacter->Write(group);
            }
        }
    }
    for (int i = 0; i < mNumTurrets; ++i)
    {
        mTurret[i]->Write(group);
    }
    SetNetLOD(0);
}

void EntityHover::ReadObject(NetPktGroup& group, NetObjState*)
{
    if (!NetGame::IsFullState())
    {
        ReadNetLOD(group);
    }
    PblMatrix matrix;
    ReadMatrix(group, matrix);
    Move(matrix);
    const PblVector3& position = GetPosition();
    memcpy(&mLastPosition, &position, sizeof(position));
    unsigned int value;
    group.Read(mBoost);
    ReadVelocity(group, mVelocity, 5120.0f, -1);
    ReadVelocity(group, mOmega, 5120.0f, -1);
    mEnergyBar.Read(group);
    ReadAngle(group, mBankPitchAngle);
    ReadAngle(group, mBankRollAngle);
    ReadAngle(group, mPitchValue);
    ReadAngle(group, mYawValue);
    float fVal;
    ReadThrust(group, fVal);
    SetThrust(fVal);
    ReadThrust(group, fVal);
    SetStrafe(fVal);
    ReadThrust(group, fVal);
    SetTurn(fVal);
    ReadThrust(group, fVal);
    SetPitch(fVal);
    if (mClass->mJumpForce > 0.0f)
    {
        group.ReadFixed(mJumpTimer, 0.0f, mClass->mJumpTimeMax, 11);
        bool jumpMode;
        group.Read(jumpMode);
        mJumpMode = jumpMode;
    }
    float health;
    group.ReadFixed(health, 0.0f, mMaxHealth, 11);
    SetCurHealth(health, true, 0);
    group.ReadBits(value, 1);
    mIsAlive = value;
    if (mMaxShield > 0.0f)
    {
        group.ReadFixed(mCurShield, 0.0f, mMaxShield, 11);
        group.ReadBits(value, 1);
        mIsShielded = value;
    }
    ReadPilots(group, this);
    if (mPlayerId >= 0)
    {
        ReadThrust(group, mTurnBuildup);
        group.Read(mTargetInfo.mIsAiming);
        bool hasTarget;
        group.Read(hasTarget);
        SetTargetLockedObj(hasTarget ? ReadObjectPtr(group) : 0);
        if (NetGame::IsFullState() || NetGame::GetJoystickIndex(mPlayerId) >= 0)
        {
            ReadTrigger(group, &mControlSprint);
            ReadTrigger(group, &mControlThrustFwd);
            if (mWeapon[0])
            {
                ReadWeapon(group, mWeapon[0]);
            }
            if (mWeapon[1])
            {
                ReadWeapon(group, mWeapon[1]);
            }
            if (mCharacter)
            {
                mCharacter->Read(group);
            }
        }
    }
    for (int i = 0; i < mNumTurrets; ++i)
    {
        mTurret[i]->Read(group);
    }
    SetNetLOD(0);
}

void EntityDroid::WriteLateState(NetPktGroup& group)
{
    WriteMatrix(group, GetMatrix());
    WriteVelocity(group, mVelocity, 5120.0f, -1);
    WriteAngle(group, mPitchValue);
    group.Write(IsThreadActive());
    WriteThrust(group, mControlMove);
    WriteThrust(group, mControlStrafe);
    WriteThrust(group, mControlTurn);
    WriteThrust(group, mControlPitch);
    WriteThrust(group, mTurnBuildup);
    group.Write(mTargetInfo.mIsAiming);
    group.WriteBits(mState, 2);
    group.WriteFixed(mKillTimer, 0.0f, 5.0f, 8);
}

void EntityDroid::ReadLateState(NetPktGroup& group)
{
    PblMatrix matrix;
    ReadMatrix(group, matrix);
    Move(matrix);
    const PblVector3& position = GetPosition();
    memcpy(&mLastPosition, &position, sizeof(position));
    ReadVelocity(group, mVelocity, 5120.0f, -1);
    ReadAngle(group, mPitchValue);
    unsigned int active;
    group.ReadBits(active, 1);
    float fVal;
    ReadThrust(group, fVal);
    SetThrust(fVal);
    ReadThrust(group, fVal);
    SetStrafe(fVal);
    ReadThrust(group, fVal);
    SetTurn(fVal);
    ReadThrust(group, fVal);
    SetPitch(fVal);
    ReadThrust(group, mTurnBuildup);
    group.Read(mTargetInfo.mIsAiming);
    group.ReadBits(reinterpret_cast<unsigned int&>(mState), 2);
    group.ReadFixed(mKillTimer, 0.0f, 5.0f, 8);
}

void EntityWalker::WriteLateState(NetPktGroup& group)
{
    WriteMatrix(group, GetMatrix());
    WriteVelocity(group, mVelocity, 5120.0f, -1);
    group.WriteBits(mDirection, 2);
    group.WriteBits(mState, 4);
    mBlend->Write(group);
    for (int i = 0; i < mLegPairCount; ++i)
    {
        mLegPairs[i]->mBlend->Write(group);
    }
    WriteAngle(group, mTotalTurn);
    WriteCosSin(group, mTurnOffset);
    WriteCosSin(group, mPitchOffset);
    WriteCosSin(group, mRollOffset);
    for (int i = 0; i < mLegPairCount; ++i)
    {
        mLegPairs[i]->Write(group);
    }
    WriteThrust(group, mControlMove);
    WriteThrust(group, mControlStrafe);
    WriteThrust(group, mControlTurn);
    WriteThrust(group, mControlPitch);
    group.WriteBits(reinterpret_cast<const unsigned int&>(mPitchValue), 32);
    group.WriteBits(reinterpret_cast<const unsigned int&>(mYawValue), 32);
    group.WriteBits(reinterpret_cast<const unsigned int&>(mLegAngle), 32);
    WriteThrust(group, mTurnBuildup);
    group.Write(mTargetInfo.mIsAiming);
    for (int i = 0; i < mNumTurrets; ++i)
    {
        ((MountedTurret&)(*mTurret[i])).WriteLateState(group);
    }
}

void EntityWalker::ReadLateState(NetPktGroup& group)
{
    PblMatrix matrix;
    ReadMatrix(group, matrix);
    Move(matrix);
    const PblVector3& position = GetPosition();
    memcpy(&mLastPosition, &position, sizeof(position));
    ReadVelocity(group, mVelocity, 5120.0f, -1);
    unsigned int bits;
    group.ReadBits(bits, 2);
    mDirection = (eDirection)bits;
    group.ReadBits(bits, 4);
    if ((int)bits != mState)
    {
        const float blendDuration = mClass->GetAnimationBlendDuration((eState)mState, (eState)bits);
        mState = bits;
        if (bits == Dead)
        {
            mClass->GetAnimation(Dying)->Setup(*mBlend, 0.0f, blendDuration, false, mDirection == Backward);
            mBlend->Update(mBlend->mTimeTotal);
            mBlend->Skip(group);
            for (int i = 0; i < mLegPairCount; ++i)
            {
                WalkerBlend& legBlend = *mLegPairs[i]->mBlend;
                mClass->GetAnimation(Dying)->Setup(legBlend, 0.0f, 0.0f, false, mDirection == Backward);
                legBlend.Update(legBlend.mTimeTotal);
                legBlend.Skip(group);
            }
        }
        else
        {
            mClass->GetAnimation(mState)->Setup(*mBlend, 0.0f, blendDuration, false, mDirection == Backward);
            mBlend->Read(group);
            for (int i = 0; i < mLegPairCount; ++i)
            {
                WalkerBlend& legBlend = *mLegPairs[i]->mBlend;
                mClass->GetAnimation(mState)->Setup(legBlend, 0.0f, 0.0f, false, mDirection == Backward);
                legBlend.Read(group);
            }
        }
    }
    else
    {
        eState animState = (eState)mState;
        if (animState == Dead)
        {
            animState = Dying;
        }
        mClass->GetAnimation(animState)->Setup(*mBlend, 0.0f, 0.0f, false, mDirection == Backward);
        mBlend->Read(group);
        for (int i = 0; i < mLegPairCount; ++i)
        {
            WalkerBlend& legBlend = *mLegPairs[i]->mBlend;
            mClass->GetAnimation(animState)->Setup(legBlend, 0.0f, 0.0f, false, mDirection == Backward);
            legBlend.Read(group);
        }
    }
    ReadAngle(group, mTotalTurn);
    ReadCosSin(group, mTurnOffset);
    ReadCosSin(group, mPitchOffset);
    ReadCosSin(group, mRollOffset);
    for (int i = 0; i < mLegPairCount; ++i)
    {
        mLegPairs[i]->Read(group);
    }
    BuildWorldMatrices();
    float fVal;
    ReadThrust(group, fVal);
    SetThrust(fVal);
    ReadThrust(group, fVal);
    SetStrafe(fVal);
    ReadThrust(group, fVal);
    SetTurn(fVal);
    ReadThrust(group, fVal);
    SetPitch(fVal);
    group.ReadBits(*(unsigned int*)&mPitchValue, 32);
    group.ReadBits(*(unsigned int*)&mYawValue, 32);
    group.ReadBits(*(unsigned int*)&mLegAngle, 32);
    ReadThrust(group, mTurnBuildup);
    group.Read(mTargetInfo.mIsAiming);
    for (int i = 0; i < mNumTurrets; ++i)
    {
        ((MountedTurret&)(*mTurret[i])).ReadLateState(group);
    }
}

void MountedTurret::WriteLateState(NetPktGroup& group)
{
    const MountedTurret& turret = *(const MountedTurret*)this;
    WriteThrust(group, turret.mControlPitch);
    WriteThrust(group, turret.mControlTurn);
    WriteUnitVector(group, turret.mAimMatrix.GetZAxis());
    WriteAngle(group, turret.mPitch);
    group.WriteFixed(turret.mOmegaPitch, -turret.mClass->mPitchRate,
                     turret.mClass->mPitchRate, 16);
    WriteAngle(group, turret.mYaw);
    group.WriteFixed(turret.mOmegaYaw, -turret.mClass->mTurnRate,
                     turret.mClass->mTurnRate, 16);
    WriteThrust(group, turret.mTurnBuildup);
    group.Write(turret.mTargetInfo.mIsAiming);
    group.WriteFixed(turret.mTurnAdjusted, -1.0f, 2.0f, 16);
    group.WriteFixed(turret.mPitchAdjusted, -1.0f, 2.0f, 16);
    group.WriteFixed(turret.mTurnAuto, -1.0f, 1.0f, 16);
    group.WriteFixed(turret.mPitchAuto, -1.0f, 1.0f, 16);
    group.Write(turret.mUsingTurnAdjusted);
}

void MountedTurret::Write(NetPktGroup& group)
{
    const int clientId = NetGame::GetCurDst();
    const int oldPrecision = SetNetLOD(0);
    if (NetGame::IsLocalTo(clientId, mPlayerId))
    {
        SetNetLOD(1);
    }
    else
    {
        SetNetLOD(oldPrecision);
    }
    WriteThrust(group, mControlPitch);
    WriteThrust(group, mControlTurn);
    WriteUnitVector(group, mAimMatrix.GetZAxis());
    WriteAngle(group, mPitch);
    group.WriteFixed(mOmegaPitch, -mClass->mPitchRate,
                     mClass->mPitchRate, 16);
    WriteAngle(group, mYaw);
    group.WriteFixed(mOmegaYaw, -mClass->mTurnRate,
                     mClass->mTurnRate, 16);
    if (mPlayerId < 0)
    {
        SetNetLOD(oldPrecision);
        return;
    }
    WriteThrust(group, mTurnBuildup);
        group.Write(mTargetInfo.mIsAiming);
        if (NetGame::IsFullState() || NetGame::IsLocalTo(clientId, mPlayerId))
        {
            if (mWeapon[0])
            {
                WriteWeapon(group, mWeapon[0]);
            }
            if (mWeapon[1])
            {
                WriteWeapon(group, mWeapon[1]);
            }
            if (mCharacter)
            {
                mCharacter->Write(group);
            }
        }
    group.WriteFixed(mTurnAdjusted, -1.0f, 2.0f, 16);
    group.WriteFixed(mPitchAdjusted, -1.0f, 2.0f, 16);
    group.WriteFixed(mTurnAuto, -1.0f, 1.0f, 16);
    group.WriteFixed(mPitchAuto, -1.0f, 1.0f, 16);
    group.Write(mUsingTurnAdjusted);
    if (mTargetLockedObj &&
        (IsNeverDies(mTargetLockedObj->GetEntityType()) ||
         GetUniqObjectId(mTargetLockedObj) != 63))
    {
        group.WriteBits(1, 1);
        WriteObjectPtr(group, mTargetLockedObj);
    }
    else
    {
        group.WriteBits(0, 1);
    }
    SetNetLOD(oldPrecision);
}

void MountedTurret::Read(NetPktGroup& group)
{
    const int oldPrecision = SetNetLOD(0);
    const bool isLocal = NetGame::GetJoystickIndex(mPlayerId) >= 0;
    if (isLocal)
    {
        SetNetLOD(1);
    }
    else
    {
        SetNetLOD(oldPrecision);
    }
    float t;
    ReadThrust(group, t);
    SetPitch(t);
    ReadThrust(group, t);
    SetTurn(t);
    PblVector3 direction;
    ReadUnitVector(group, direction);
    ReadAngle(group, mPitch);
    group.ReadFixed(mOmegaPitch, -mClass->mPitchRate, mClass->mPitchRate, 16);
    ReadAngle(group, mYaw);
    group.ReadFixed(mOmegaYaw, -mClass->mTurnRate, mClass->mTurnRate, 16);

    const PblMatrix& parentMatrix = mParent->GetMatrix();
    PblVector3 mountPos = mClass->mMountPos;
    PblVector3 mountUp = mClass->mMountUp;
    if (mPose && mClass->mParentHash)
    {
        const PblMatrix* bone = mPose->Find(mClass->mParentHash);
        if (bone)
        {
            mountPos = bone->ApplyTransform(mClass->mMountPos);
            mountUp = bone->ApplyRotation(mClass->mMountUp);
        }
    }
    mountPos = parentMatrix.ApplyTransform(mountPos);
    mountUp = parentMatrix.ApplyRotation(mountUp);
    mAimMatrix = DirectionMatrix(direction, mountUp, mountPos);

    if (mPlayerId >= 0)
    {
        ReadThrust(group, mTurnBuildup);
        group.Read(mTargetInfo.mIsAiming);
        if (NetGame::IsFullState() || NetGame::GetJoystickIndex(mPlayerId) >= 0)
        {
            if (mWeapon[0])
            {
                ReadWeapon(group, mWeapon[0]);
            }
            if (mWeapon[1])
            {
                ReadWeapon(group, mWeapon[1]);
            }
            if (mCharacter)
            {
                mCharacter->Read(group);
            }
        }
        group.ReadFixed(mTurnAdjusted, -1.0f, 2.0f, 16);
        group.ReadFixed(mPitchAdjusted, -1.0f, 2.0f, 16);
        group.ReadFixed(mTurnAuto, -1.0f, 1.0f, 16);
        group.ReadFixed(mPitchAuto, -1.0f, 1.0f, 16);
        group.Read(mUsingTurnAdjusted);
        bool hasTarget;
        group.Read(hasTarget);
        SetTargetLockedObj(hasTarget ? ReadObjectPtr(group) : 0);
    }
    if (isLocal)
    {
        for (int i = 0; i < 4; ++i)
        {
            if (mAimer[i])
            {
                mAimer[i]->Read(group);
            }
        }
    }
    SetNetLOD(oldPrecision);
}

static void WritePilots(NetPktGroup& group, GameObject* owner)
{
    for (PblList<Controllable>::Itor it(owner->GetControllableList()); it; ++it)
    {
        Controllable& control = *it;
        const PilotType type = control.GetPilotType();
        if (type == PILOT_NONE || type == PILOT_SELF)
        {
            continue;
        }
        Controllable* pPilot = control.GetPilot();
        Character* pCharacter = 0;
        if (pPilot)
        {
            Trackable* pTrackable = static_cast<Trackable*>(pPilot);
            AddSendLate(pTrackable->GetGameObject(), owner);
            pCharacter = pPilot->mCharacter;
        }
        WriteCharacter(group, pCharacter);
    }
}

static void ReadPilots(NetPktGroup& group, GameObject* owner)
{
    for (PblList<Controllable>::Itor it(owner->GetControllableList()); it; ++it)
    {
        Controllable& control = *it;
        const PilotType type = control.GetPilotType();
        if (type == PILOT_NONE || type == PILOT_SELF)
        {
            continue;
        }

        Controllable* oldPilot = control.GetPilot();
        Character* character = ReadCharacter(group);
        if (character)
        {
            Controllable* newPilot = character->GetUnit();
            if (oldPilot != newPilot)
            {
                if (oldPilot)
                {
                    Character* oldCharacter = oldPilot->mCharacter;
                    if (oldCharacter)
                    {
                        if (oldCharacter->mRemote)
                        {
                            Trackable* trackable = static_cast<Trackable*>(oldCharacter->mRemote);
                            if (trackable->GetGameObject() == owner)
                            {
                                oldCharacter->SetRemote(0);
                            }
                        }
                        if (oldCharacter->mVehicle)
                        {
                            Trackable* trackable = static_cast<Trackable*>(oldCharacter->mVehicle);
                            if (trackable->GetGameObject() == owner)
                            {
                                oldCharacter->SetVehicle(0);
                            }
                        }
                    }
                    control.SetPilot(0);
                }
                if (newPilot)
                {
                    if (character->mRemote && character->mRemote->GetPilot() == newPilot)
                    {
                        character->mRemote->SetPilot(0);
                        character->SetRemote(0);
                    }
                    if (character->mVehicle && character->mVehicle->GetPilot() == newPilot)
                    {
                        character->mVehicle->SetPilot(0);
                        character->SetVehicle(0);
                    }
                }
                control.SetPilot(newPilot);
                if (control.GetPilotType() == PILOT_REMOTE)
                {
                    character->SetRemote(&control);
                }
                else if (control.GetPilotType() == PILOT_VEHICLE)
                {
                    character->SetVehicle(&control);
                    if (newPilot)
                    {
                        Entity* entity = newPilot->GetEntity();
                        if (entity && entity->IsRtti(EntitySoldier::rttiHashEntitySoldier))
                        {
                            static_cast<EntitySoldier*>(entity)->TurnOffJetEffect();
                        }
                    }
                }
            }
        }
        else if (oldPilot)
        {
            Character* oldCharacter = oldPilot->mCharacter;
            if (oldCharacter)
            {
                if (oldCharacter->mRemote)
                {
                    Trackable* trackable = static_cast<Trackable*>(oldCharacter->mRemote);
                    if (trackable->GetGameObject() == owner)
                    {
                        oldCharacter->SetRemote(0);
                    }
                }
                if (oldCharacter->mVehicle)
                {
                    Trackable* trackable = static_cast<Trackable*>(oldCharacter->mVehicle);
                    if (trackable->GetGameObject() == owner)
                    {
                        oldCharacter->SetVehicle(0);
                    }
                }
            }
            control.SetPilot(0);
        }
    }
}

void MountedTurret::ReadLateState(NetPktGroup& group)
{
    float t;
    ReadThrust(group, t);
    SetPitch(t);
    ReadThrust(group, t);
    SetTurn(t);
    PblVector3 direction;
    ReadUnitVector(group, direction);
    ReadAngle(group, mPitch);
    group.ReadFixed(mOmegaPitch, -mClass->mPitchRate, mClass->mPitchRate, 16);
    ReadAngle(group, mYaw);
    group.ReadFixed(mOmegaYaw, -mClass->mTurnRate, mClass->mTurnRate, 16);

    const PblMatrix& parentMatrix = mParent->GetMatrix();
    PblVector3 mountPos = mClass->mMountPos;
    PblVector3 mountUp = mClass->mMountUp;
    if (mPose && mClass->mParentHash)
    {
        const PblMatrix* bone = mPose->Find(mClass->mParentHash);
        if (bone)
        {
            mountPos = bone->ApplyTransform(mClass->mMountPos);
            mountUp = bone->ApplyRotation(mClass->mMountUp);
        }
    }
    mountPos = parentMatrix.ApplyTransform(mountPos);
    mountUp = parentMatrix.ApplyRotation(mountUp);
    mAimMatrix = DirectionMatrix(direction, mountUp, mountPos);

    ReadThrust(group, mTurnBuildup);
    group.Read(mTargetInfo.mIsAiming);
    group.ReadFixed(mTurnAdjusted, -1.0f, 2.0f, 16);
    group.ReadFixed(mPitchAdjusted, -1.0f, 2.0f, 16);
    group.ReadFixed(mTurnAuto, -1.0f, 1.0f, 16);
    group.ReadFixed(mPitchAuto, -1.0f, 1.0f, 16);
    group.Read(mUsingTurnAdjusted);
}

void EntityHover::WriteLateState(NetPktGroup& group)
{
    WriteMatrix(group, GetMatrix());
    WriteVelocity(group, mVelocity, 5120.0f, -1);
    WriteVelocity(group, mOmega, 5120.0f, -1);
    WriteAngle(group, mBankPitchAngle);
    WriteAngle(group, mBankRollAngle);
    WriteAngle(group, mPitchValue);
    WriteAngle(group, mYawValue);
    WriteThrust(group, mControlMove);
    WriteThrust(group, mControlStrafe);
    WriteThrust(group, mControlTurn);
    WriteThrust(group, mControlPitch);
    if (mClass->mJumpForce > 0.0f)
    {
        group.WriteFixed(mJumpTimer, 0.0f, mClass->mJumpTimeMax, 11);
        group.Write(mJumpMode);
    }
    WriteThrust(group, mTurnBuildup);
    group.Write(mTargetInfo.mIsAiming);
    for (int i = 0; i < mNumTurrets; ++i)
    {
        ((MountedTurret&)(*mTurret[i])).WriteLateState(group);
    }
}

void EntityHover::ReadLateState(NetPktGroup& group)
{
    PblMatrix matrix;
    ReadMatrix(group, matrix);
    Move(matrix);
    const PblVector3& position = GetPosition();
    memcpy(&mLastPosition, &position, sizeof(position));
    ReadVelocity(group, mVelocity, 5120.0f, -1);
    ReadVelocity(group, mOmega, 5120.0f, -1);
    ReadAngle(group, mBankPitchAngle);
    ReadAngle(group, mBankRollAngle);
    ReadAngle(group, mPitchValue);
    ReadAngle(group, mYawValue);
    float fVal;
    ReadThrust(group, fVal);
    SetThrust(fVal);
    ReadThrust(group, fVal);
    SetStrafe(fVal);
    ReadThrust(group, fVal);
    SetTurn(fVal);
    ReadThrust(group, fVal);
    SetPitch(fVal);
    if (mClass->mJumpForce > 0.0f)
    {
        group.ReadFixed(mJumpTimer, 0.0f, mClass->mJumpTimeMax, 11);
        unsigned int jump;
        group.ReadBits(jump, 1);
        mJumpMode = jump != 0;
    }
    ReadThrust(group, mTurnBuildup);
    group.Read(mTargetInfo.mIsAiming);
    for (int i = 0; i < mNumTurrets; ++i)
    {
        ((MountedTurret&)(*mTurret[i])).ReadLateState(group);
    }
}

void ReadQuaternion(NetPktGroup& group, PblQuaternion& value);
void WriteQuaternion(NetPktGroup& group, const PblQuaternion& value);

void WriteUnitVector(NetPktGroup& group, const PblVector3& value)
{
    WriteFixed(unitConvert, group, value.x);
    WriteFixed(unitConvert, group, value.y);
    WriteFixed(unitConvert, group, value.z);
}

void ReadUnitVector(NetPktGroup& group, PblVector3& value)
{
    float x, y, z;
    ReadFixed(unitConvert, group, x);
    ReadFixed(unitConvert, group, y);
    ReadFixed(unitConvert, group, z);
    value = PblVector3(x, y, z);
}

void WritePositionVector(NetPktGroup& group, const PblVector3& value)
{
    WriteFixed(positionXZConvert, group, value.x);
    WriteFixed(positionYConvert, group, value.y);
    WriteFixed(positionXZConvert, group, value.z);
}

void ReadPositionVector(NetPktGroup& group, PblVector3& value)
{
    float x, y, z;
    ReadFixed(positionXZConvert, group, x);
    ReadFixed(positionYConvert, group, y);
    ReadFixed(positionXZConvert, group, z);
    value = PblVector3(x, y, z);
}

void WriteMatrix(NetPktGroup& group, const PblMatrix& value)
{
    PblQuaternion q(value);
    WriteQuaternion(group, q);
    WritePositionVector(group, value.GetTranslation());
}

void ReadMatrix(NetPktGroup& group, PblMatrix& matrix)
{
    PblQuaternion rotation;
    ReadQuaternion(group, rotation);
    PblVector3 position;
    ReadPositionVector(group, position);
    matrix = PblMatrix(rotation, position);
}

void WriteQuaternion(NetPktGroup& group, const PblQuaternion& value)
{
    WriteFixed(quatConvert, group, value._fX);
    WriteFixed(quatConvert, group, value._fY);
    WriteFixed(quatConvert, group, value._fZ);
    WriteFixed(quatConvert, group, value._fS);
}

void ReadQuaternion(NetPktGroup& group, PblQuaternion& value)
{
    float fX, fY, fZ, fS;
    ReadFixed(quatConvert, group, fX);
    ReadFixed(quatConvert, group, fY);
    ReadFixed(quatConvert, group, fZ);
    ReadFixed(quatConvert, group, fS);
    value.SetX(fX);
    value.SetY(fY);
    value.SetZ(fZ);
    value.SetS(fS);
}

void WriteVelocity(NetPktGroup& group, const PblVector3& value, float fMaxSpeed,
                int forceBits)
{
    const float length = Length(value);
    bool present = false;
    if (length > 0.0001f)
    {
        present = true;
    }
    group.Write(present);
    if (!present)
    {
        return;
    }
    int numBits = 1;
    if (forceBits != -1)
    {
        numBits = forceBits;
    }
    else
    {
        const int units = (int)(fMaxSpeed * 20.0f);
        if (units > 1)
        {
            do
            {
                if (numBits >= 32)
                {
                    break;
                }
                ++numBits;
            }
            while ((1 << (numBits - 1)) < units);
        }
    }
    const PblVector3 direction = value / length;
    WriteUnitVector(group, direction);
    group.WriteFixed(length, 0.0f, fMaxSpeed, numBits);
}

void ReadVelocity(NetPktGroup& group, PblVector3& value, float fMaxSpeed, int forceBits)
{
    unsigned int present;
    group.ReadBits(present, 1);
    if (present)
    {
        int numBits = 1;
        if (forceBits != -1)
        {
            numBits = forceBits;
        }
        else
        {
            const int units = (int)(fMaxSpeed * 20.0f);
            if (units > 1)
            {
                do
                {
                    if (numBits >= 32)
                    {
                        break;
                    }
                    ++numBits;
                }
                while ((1 << (numBits - 1)) < units);
            }
        }
        PblVector3 direction;
        ReadUnitVector(group, direction);
        float length;
        group.ReadFixed(length, 0.0f, fMaxSpeed, numBits);
        value = direction * length;
    }
    else
    {
        value.x = 0.0f;
        value.y = 0.0f;
        value.z = 0.0f;
    }
}

void WriteCharacter(NetPktGroup& group, const Character* pCharacter)
{
    int index = 0;
    unsigned int kind;
    int bits = 0;
    if (!pCharacter)
    {
        kind = 0;
    }
    else
    {
        Character* pBase = Character::GetPtr(0);
        index = (int)(pCharacter - pBase);
        if (index < 16) { kind = 1; bits = 4; }
        else if (index < 64) { kind = 2; bits = 6; }
        else { kind = 3; bits = 8; }
    }
    group.WriteBits(kind, 2);
    if (kind)
    {
        group.WriteBits((unsigned int)index, bits);
    }
}

Character* ReadCharacter(NetPktGroup& group)
{
    unsigned int kind;
    group.ReadBits(kind, 2);
    if (!kind)
    {
        return 0;
    }
    const int bits = kind == 1 ? 4 : (kind == 2 ? 6 : 8);
    unsigned int index;
    group.ReadBits(index, bits);
    return Character::GetPtr((int)index);
}

void PowerupItem::WriteObject(NetPktGroup& group, NetObjState*)
{
    WriteMatrix(group, GetMatrix());
    WriteVelocity(group, mVelocity, 5120.0f, -1);
    group.WriteFixed(mLifeTimer, -1.0f, mClass->mLifeSpan, 8);
    group.Write(mStationary);
}

void PowerupItem::ReadObject(NetPktGroup& group, NetObjState*)
{
    PblMatrix matrix;
    ReadMatrix(group, matrix);
    SetMatrix(matrix);
    const PblVector3& position = GetPosition();
    memcpy(&mLastPosition, &position, sizeof(position));
    RedSceneObject* pScene = this;
    pScene->Deactivate();
    pScene->Activate();
    ReadVelocity(group, mVelocity, 5120.0f, -1);
    group.ReadFixed(mLifeTimer, -1.0f, mClass->mLifeSpan, 8);
    group.Read(mStationary);
}

void EntitySoldier::ResetObject()
{
    mVelocity.SetAll(0.0f);
    mFlags |= flags_footprintLeft | flags_isGrounded;
    mGroundNormal = PblVector3(0.0f, 1.0f, 0.0f);
    mPitchValue = 0.0f;
    mPitchOffset = 0.0f;
    mPitchVelocity = 0.0f;
    mKickScale = 0.0f;
    mKickBuild = 0.0f;
    ClearControllable();
    mStanceIndex = 0;
    mState = SoldierState::STAND;
    mOldState = SoldierState::STAND;
    mStateTimer = 0.0f;
    mSoldierAnimator = 0;
    mEyePoint = mClass->mCameraSettings[mStanceIndex][mTargetInfo.mIsAiming].CalcEyePoint(mMatrix);
    mEyeDir = mMatrix.GetZAxis();
    mSoundState = 0;
    mFlags = 0;
    mSpeedPrev = 0.0f;
    mDistanceMoved = 0.0f;
    mInputLockTime = 0.0f;
    mLeftFootElevation = 0.0f;
    mRightFootElevation = 0.0f;
    mDrownTime = mClass->mDrownTime;
    mFlyingInFirstPerson = 0;
    mAILastCollisionNormal = PblVector3(0.0f, 0.0f, 0.0f);
    mFoliageCollisionTime = 0.0f;
    mForceFrameNum1 = -1.0f;
    mForceFrameNum2 = -1.0f;
    mForceFrameBlend = -1.0f;
}

void EntityBuilding::WriteObject(NetPktGroup& group, NetObjState*)
{
    group.WriteFixed(mCurHealth, 0.0f, mMaxHealth, 11);
    group.WriteFixed(mCurShield, 0.0f, mMaxShield, 11);
    group.WriteBits(mIsShielded, 1);
    group.WriteBits(mState, 3);
}

void EntityBuilding::ReadObject(NetPktGroup& group, NetObjState*)
{
    float fHealth;
    group.ReadFixed(fHealth, 0.0f, mMaxHealth, 11);
    group.ReadFixed(mCurShield, 0.0f, mMaxShield, 11);
    unsigned int value;
    group.ReadBits(value, 1);
    mIsShielded = value;
    group.ReadBits(value, 3);
    const int state = (int)value;
    if (!(0.0f >= fHealth) && state != 1)
    {
        SetCurHealth(fHealth, true, 0);
    }
    else
    {
        SetCurHealth(0.0f, true, 0);
        EntityBuilding::Kill();
        mCurHealth = fHealth;
    }
    if (mState != 0 && state == 0 && fHealth >= mMaxHealth)
    {
        EntityBuilding::Respawn();
        Damageable::HealthChangeCallback(false, 0.0f);
    }
    mState = (STATE)state;
}

void EntityTrap::WriteObject(NetPktGroup& group, NetObjState* pState)
{
    EntityBuilding::WriteObject(group, pState);
    group.Write(mTriggered);
}

void EntityTrap::ReadObject(NetPktGroup& group, NetObjState* pState)
{
    EntityBuilding::ReadObject(group, pState);
    group.Read(mTriggered);
}

GameObject* EntityTrap::AddToClient()
{
    if (NetGame::IsOneWorld())
    {
        if (!NetGame::IsHost())
        {
            DeactivateThread();
            Thread::EnterClient();
            ActivateThread(0, PER_LOCAL_TURN);
            Thread::LeaveClient();
        }
        return this;
    }
    Deactivate();
    TargetManager::RemoveTarget(this);
    NetGame::EnterClient();
    EntityDesc desc;
    desc.mMatrix = GetMatrix();
    desc.mNameId = 0;
    desc.mPlayerId = -1;
    GameObject* pClient = (GameObject*)GetEntityClass()->Build(desc);
    PAAnimationGroup::ClientGeometryCreated(this, pClient);
    pClient->Init();
    pClient->BuildEffects();
    NetGame::LeaveClient();
    return pClient->GetGameObject();
}

void EntityRemoteTerminal::WriteObject(NetPktGroup& group, NetObjState*)
{
    WritePilots(group, this);
}

void EntityRemoteTerminal::ReadObject(NetPktGroup& group, NetObjState*)
{
    ReadPilots(group, this);
}

void EntityRemoteTerminal::AddSends(void (*pfnSend)(GameObject*, int), int iArg)
{
    AddSendPilots(pfnSend, this, iArg);
}

GameObject* EntityRemoteTerminal::AddToClient()
{
    if (NetGame::IsOneWorld())
    {
        if (!NetGame::IsHost())
        {
            DeactivatePhysics();
            const PblList<Controllable>& list = GetControllableList();
            for (PblList<Controllable>::Itor it(&list); it; ++it)
            {
                Controllable* pControl = it;
                pControl->ReleaseController();
            }
            NetGame::EnterClient();
            ActivatePhysics();
            for (PblList<Controllable>::Itor it(&list); it; ++it)
            {
                Controllable* pControl = it;
                pControl->SetupController();
            }
            NetGame::LeaveClient();
        }
        return this;
    }
    Deactivate();
    TargetManager::RemoveTarget(this);
    NetGame::EnterClient();
    EntityDesc desc;
    desc.mMatrix = static_cast<CollisionObject*>(this)->GetMatrix();
    desc.mNameId = 0;
    desc.mPlayerId = -1;
    Entity* pClient = GetEntityClass()->Build(desc);
    NetGame::LeaveClient();
    return pClient->GetGameObject();
}

void EntityMine::WriteObject(NetPktGroup& group, NetObjState*)
{
    WriteMatrix(group, GetMatrix());
    WriteVelocity(group, mVelocity, 5120.0f, -1);
    group.WriteFixed(mLifeTimer, -1.0f, mClass->mLifeSpan, 8);
    group.Write(mStationary);
    group.Write(mTrigger);
    WriteCharacter(group, mOwner);
    const bool bStuck = mStickInfo != 0;
    group.Write(bStuck);
    if (!bStuck)
    {
        return;
    }
    const CollisionObject* pColl = mStickInfo->mCollObject;
    const bool bObject = pColl && pColl->GetGameObject();
    group.WriteBits(bObject ? 1u : 0u, 1);
    if (!bObject)
    {
        return;
    }
    pColl = mStickInfo->mCollObject;
    WriteObjectPtr(group, pColl->GetGameObject());
    group.WriteBits(mStickInfo->mCollBodyID, 4);
    WritePositionVector(group, mStickInfo->mLocalPosition);
    WriteQuaternion(group, mStickInfo->mLocalRotation);
}

void EntityMine::ReadObject(NetPktGroup& group, NetObjState*)
{
    PblMatrix matrix;
    ReadMatrix(group, matrix);
    SetMatrix(matrix);
    const PblVector3& position = GetPosition();
    memcpy(&mLastPosition, &position, sizeof(position));
    RedSceneObject* pScene = this;
    pScene->Deactivate();
    pScene->Activate();
    ReadVelocity(group, mVelocity, 5120.0f, -1);
    group.ReadFixed(mLifeTimer, -1.0f, mClass->mLifeSpan, 8);
    unsigned int bit;
    group.Read(mStationary);
    group.Read(mTrigger);
    mOwner = ReadCharacter(group);
    group.ReadBits(bit, 1);
    if (bit)
    {
        group.ReadBits(bit, 1);
        if (bit)
        {
            GameObject* pObject = ReadObjectPtr(group);
            unsigned int body;
            PblVector3 position;
            PblQuaternion rotation;
            group.ReadBits(body, 4);
            ReadPositionVector(group, position);
            ReadQuaternion(group, rotation);
            if (!mStickInfo)
            {
                mStickInfo = new StickInfo;
                mStickInfo->mCollObject = pObject->GetCollisionObject();
                mStickInfo->mCollHandle = pObject;
                mStickInfo->mLocalPosition = position;
                mStickInfo->mLocalRotation = rotation;
                mStickInfo->mCollBodyID = body;
            }
        }
    }
    mNetDead = false;
}

class CannonStrengthConvert : public ConvertValues
{
public:
    float GetMin() const { return 0.0f; }
    float GetMax() const { return 1.0f; }
    int GetBits() const { return 8; }
};

static CannonStrengthConvert cannonStrengthConvert;

template void WriteFixed<CannonStrengthConvert>(CannonStrengthConvert&, NetPktGroup&, float);

template void ReadFixed<CannonStrengthConvert>(CannonStrengthConvert&, NetPktGroup&, float&);

template void WriteFixed<QuatConvert>(QuatConvert&, NetPktGroup&, float);
template void ReadFixed<QuatConvert>(QuatConvert&, NetPktGroup&, float&);
template void WriteFixed<UnitConvert>(UnitConvert&, NetPktGroup&, float);
template void ReadFixed<UnitConvert>(UnitConvert&, NetPktGroup&, float&);
template void WriteFixed<PositionXZConvert>(PositionXZConvert&, NetPktGroup&, float);
template void ReadFixed<PositionXZConvert>(PositionXZConvert&, NetPktGroup&, float&);
template void WriteFixed<PositionYConvert>(PositionYConvert&, NetPktGroup&, float);
template void ReadFixed<PositionYConvert>(PositionYConvert&, NetPktGroup&, float&);

template void WriteFixed<SwitchConvert>(SwitchConvert&, NetPktGroup&, float);
template void WriteFixed<ThrustConvert>(ThrustConvert&, NetPktGroup&, float);
template void ReadFixed<ThrustConvert>(ThrustConvert&, NetPktGroup&, float&);
template void ReadFixed<SwitchConvert>(SwitchConvert&, NetPktGroup&, float&);
template void WriteFixed<AngleConvert>(AngleConvert&, NetPktGroup&, float);
template void ReadFixed<AngleConvert>(AngleConvert&, NetPktGroup&, float&);
template void WriteFixed<JetFuelConvert>(JetFuelConvert&, NetPktGroup&, float);
template void ReadFixed<JetFuelConvert>(JetFuelConvert&, NetPktGroup&, float&);

void EnergyBar::Write(NetPktGroup& group) const
{
    group.Write(m_bOverheat != 0);
    if (m_bOverheat)
    {
        group.WriteFixed(m_fEnergy, m_pClass->m_fEnergyMin, m_pClass->m_fEnergyOverheat, 12);
    }
    else
    {
        group.WriteFixed(m_fEnergy, 0.0f, m_pClass->m_fEnergyMax, 12);
    }
}

void EnergyBar::Read(NetPktGroup& group)
{
    unsigned int uOverheat;
    group.ReadBits(uOverheat, 1);
    m_bOverheat = uOverheat != 0;
    if (m_bOverheat)
    {
        group.ReadFixed(m_fEnergy, m_pClass->m_fEnergyMin, m_pClass->m_fEnergyOverheat, 12);
    }
    else
    {
        group.ReadFixed(m_fEnergy, 0.0f, m_pClass->m_fEnergyMax, 12);
    }
}

void AmmoCounter::Write(NetPktGroup& group) const
{
    int iRoundsPerClip = m_pClass->mRoundsPerClip;
    if (iRoundsPerClip == 0x7fffffff)
    {
        return;
    }

    int iBits = 0;
    for (int i = iRoundsPerClip; i > 0; i >>= 1)
    {
        ++iBits;
    }
    group.WriteBits((int)(mCurClip * (float)iRoundsPerClip), iBits);

    if (mMaxClips != FLT_MAX)
    {
        int iClipBits = 0;
        for (int i = (int)(mMaxClips * (float)iRoundsPerClip); i > 0; i >>= 1)
        {
            ++iClipBits;
        }
        group.WriteBits((int)(mNumClips * (float)iRoundsPerClip), iClipBits);
    }
}

void AmmoCounter::Read(NetPktGroup& group)
{
    int iRoundsPerClip = m_pClass->mRoundsPerClip;
    if (iRoundsPerClip == 0x7fffffff)
    {
        return;
    }

    int iBits = 0;
    for (int i = iRoundsPerClip; i > 0; i >>= 1)
    {
        ++iBits;
    }
    unsigned int uRounds;
    group.ReadBits(uRounds, iBits);

    float fRoundsPerClip = (float)iRoundsPerClip;
    float fCurClip = ((float)uRounds + 0.0001f) / fRoundsPerClip;
    mCurClip = (fCurClip < 0.0f) ? 0.0f : ((fCurClip > 1.0f) ? 1.0f : fCurClip);

    if (mMaxClips != FLT_MAX)
    {
        int iClipBits = 0;
        for (int i = (int)(mMaxClips * fRoundsPerClip); i > 0; i >>= 1)
        {
            ++iClipBits;
        }
        bool bInClip = uRounds != 0;
        group.ReadBits(uRounds, iClipBits);
        float fNumClips = ((float)uRounds + 0.0001f) / fRoundsPerClip;
        float fMaxClips = mMaxClips - (float)bInClip;
        mNumClips = (fNumClips < 0.0f) ? 0.0f : ((fNumClips > fMaxClips) ? fMaxClips : fNumClips);
    }
}

void Character::Write(NetPktGroup& group)
{
    for (int i = 0; i < 3; ++i)
    {
        if (mObjectHitTimer[i] > 0.0f)
        {
            group.WriteBits(1, 1);
            group.WriteFixed(mObjectHitTimer[i], 0.0f, 0.5f, 7);
        }
        else
        {
            group.WriteBits(0, 1);
        }
    }
}

void Character::Read(NetPktGroup& group)
{
    for (int i = 0; i < 3; ++i)
    {
        unsigned int uHit;
        group.ReadBits(uHit, 1);
        if (uHit)
        {
            group.ReadFixed(mObjectHitTimer[i], 0.0f, 0.5f, 7);
        }
        else
        {
            mObjectHitTimer[i] = 0.0f;
        }
    }
}

void Weapon::Write(NetPktGroup& group)
{
    group.WriteBits(mState, 4);
    if (mClass->mRoundsPerShot > 0.0f)
    {
        m_pAmmoCounter->Write(group);
    }
    if (mClass->mHeatPerShot > 0.0f)
    {
        m_pEnergyBar->Write(group);
    }
    if (mState != IDLE)
    {
        group.WriteBits(*(const unsigned int*)&mStateTimer, 32);
    }

    if (mOwner->mTargetInfo.mIsAiming)
    {
        const WeaponClass* pClass = mClass;
        if (pClass->mZoomMin != pClass->mZoomMax)
        {
            if (pClass->mZoomRate == 0.0f)
            {
                group.Write(mZoom == pClass->mZoomMax);
            }
            else
            {
                group.WriteFixed(mZoom, pClass->mZoomMin, pClass->mZoomMax, 5);
            }
        }
    }

    if (mAimer->mNextAimer != mAimer)
    {
        for (int i = 0; i < mOwner->GetWeaponCount(); ++i)
        {
            if (mOwner->GetWeaponPtr(i) == this)
            {
                const Aimer* pAimer = mOwner->GetAimer(i);
                if (pAimer)
                {
                    unsigned int uNumAimers = 0;
                    for (const AimerClass* pAimerClass = pAimer->mClass; pAimerClass;
                         pAimerClass = pAimerClass->mNextAimerClass)
                    {
                        ++uNumAimers;
                    }
                    int iBits = 0;
                    for (unsigned int u = uNumAimers - 1; u; u >>= 1)
                    {
                        ++iBits;
                    }
                    unsigned int uIndex = 0;
                    for (; pAimer != mAimer; pAimer = pAimer->mNextAimer)
                    {
                        ++uIndex;
                    }
                    group.WriteBits(uIndex, iBits);
                }
                break;
            }
        }
    }

    int iNumBarrels = mAimer->mClass->mNumBarrels;
    if (iNumBarrels > 1)
    {
        int iBits = 0;
        for (unsigned int u = iNumBarrels - 1; u; u >>= 1)
        {
            ++iBits;
        }
        group.WriteBits(mAimer->mCurrentBarrel, iBits);
    }
}

void Weapon::Read(NetPktGroup& group)
{
    group.ReadBits((unsigned int&)mState, 4);
    if (mState != CHARGE && mChargeUpEmitter)
    {
        mChargeUpEmitter->StopNow();
    }
    if (mClass->mRoundsPerShot > 0.0f)
    {
        m_pAmmoCounter->Read(group);
    }
    if (mClass->mHeatPerShot > 0.0f)
    {
        m_pEnergyBar->Read(group);
    }
    if (mState != IDLE)
    {
        group.ReadBits((unsigned int&)mStateTimer, 32);
    }

    if (mOwner->mTargetInfo.mIsAiming)
    {
        const WeaponClass* pClass = mClass;
        if (pClass->mZoomMin != pClass->mZoomMax)
        {
            if (pClass->mZoomRate == 0.0f)
            {
                unsigned int uZoomed;
                group.ReadBits(uZoomed, 1);
                if (uZoomed)
                {
                    mZoom = mClass->mZoomMax;
                    mZoomTurnScale = mClass->mZoomTurnDivisorMax;
                }
                else
                {
                    mZoom = mClass->mZoomMin;
                    mZoomTurnScale = mClass->mZoomTurnDivisorMin;
                }
            }
            else
            {
                group.ReadFixed(mZoom, pClass->mZoomMin, pClass->mZoomMax, 5);
                UpdateZoom(0.0f, 0.0f);
            }
        }
    }

    if (mAimer->mNextAimer != mAimer)
    {
        for (int i = 0; i < mOwner->GetWeaponCount(); ++i)
        {
            if (mOwner->GetWeaponPtr(i) == this)
            {
                Aimer* pAimer = const_cast<Aimer*>(mOwner->GetAimer(i));
                if (pAimer)
                {
                    unsigned int uNumAimers = 0;
                    for (const AimerClass* pAimerClass = pAimer->mClass; pAimerClass;
                         pAimerClass = pAimerClass->mNextAimerClass)
                    {
                        ++uNumAimers;
                    }
                    int iBits = 0;
                    for (unsigned int u = uNumAimers - 1; u; u >>= 1)
                    {
                        ++iBits;
                    }
                    unsigned int uIndex;
                    group.ReadBits(uIndex, iBits);
                    for (mAimer = pAimer; uIndex; --uIndex)
                    {
                        mAimer = mAimer->mNextAimer;
                    }
                }
                break;
            }
        }
    }

    int iNumBarrels = mAimer->mClass->mNumBarrels;
    if (iNumBarrels > 1)
    {
        int iBits = 0;
        for (unsigned int u = iNumBarrels - 1; u; u >>= 1)
        {
            ++iBits;
        }
        group.ReadBits((unsigned int&)mAimer->mCurrentBarrel, iBits);
    }
}

void WeaponCannon::Write(NetPktGroup& group)
{
    Weapon::Write(group);
    WriteFixed(cannonStrengthConvert, group, mStrength);
    group.WriteFixed(mKickSpread,
        -static_cast<const WeaponCannonClass*>(mClass)->mSpreadThreshold,
        static_cast<const WeaponCannonClass*>(mClass)->mSpreadLimit, 13);
    if (static_cast<const WeaponCannonClass*>(mClass)->mSecondaryOrdnancePeriod &&
        static_cast<const WeaponCannonClass*>(mClass)->mSecondaryOrdnanceClass)
    {
        group.WriteBits(mOrdCounter, 32);
    }
    float fWarmCoolTime =
        static_cast<const WeaponCannonClass*>(mClass)->mWarmUpTime >
                static_cast<const WeaponCannonClass*>(mClass)->mCoolDownTime
            ? static_cast<const WeaponCannonClass*>(mClass)->mWarmUpTime
            : static_cast<const WeaponCannonClass*>(mClass)->mCoolDownTime;
    if (fWarmCoolTime > 0.0f)
    {
        group.WriteFixed(mWarmCoolTimer, 0.0f, fWarmCoolTime, 8);
    }
    group.Write(mWarmUp);
    group.WriteBits(mSalvoCount, 6);
    float fSalvoDelay =
        static_cast<const WeaponCannonClass*>(mClass)->mSalvoDelayMax >
                static_cast<const WeaponCannonClass*>(mClass)->mInitialSalvoDelay
            ? static_cast<const WeaponCannonClass*>(mClass)->mSalvoDelayMax
            : static_cast<const WeaponCannonClass*>(mClass)->mInitialSalvoDelay;
    group.WriteFixed(mSalvoDelay, -1.0f, fSalvoDelay, 15);
    if (mState == FIRE || mState == FIRE2)
    {
        group.WriteFixed(mStateLimit,
            static_cast<const WeaponCannonClass*>(mClass)->mShotDelayMin,
            static_cast<const WeaponCannonClass*>(mClass)->mShotDelayMax, 6);
    }
}

void WeaponCannon::Read(NetPktGroup& group)
{
    Weapon::Read(group);
    ReadFixed(cannonStrengthConvert, group, mStrength);
    group.ReadFixed(mKickSpread,
        -static_cast<const WeaponCannonClass*>(mClass)->mSpreadThreshold,
        static_cast<const WeaponCannonClass*>(mClass)->mSpreadLimit, 13);
    if (static_cast<const WeaponCannonClass*>(mClass)->mSecondaryOrdnancePeriod &&
        static_cast<const WeaponCannonClass*>(mClass)->mSecondaryOrdnanceClass)
    {
        group.ReadBits((unsigned int&)mOrdCounter, 32);
    }
    float fWarmCoolTime =
        static_cast<const WeaponCannonClass*>(mClass)->mWarmUpTime >
                static_cast<const WeaponCannonClass*>(mClass)->mCoolDownTime
            ? static_cast<const WeaponCannonClass*>(mClass)->mWarmUpTime
            : static_cast<const WeaponCannonClass*>(mClass)->mCoolDownTime;
    if (fWarmCoolTime > 0.0f)
    {
        group.ReadFixed(mWarmCoolTimer, 0.0f, fWarmCoolTime, 8);
    }
    unsigned int uWarmUp;
    group.ReadBits(uWarmUp, 1);
    mWarmUp = uWarmUp != 0;
    group.ReadBits((unsigned int&)mSalvoCount, 6);
    float fSalvoDelay =
        static_cast<const WeaponCannonClass*>(mClass)->mSalvoDelayMax >
                static_cast<const WeaponCannonClass*>(mClass)->mInitialSalvoDelay
            ? static_cast<const WeaponCannonClass*>(mClass)->mSalvoDelayMax
            : static_cast<const WeaponCannonClass*>(mClass)->mInitialSalvoDelay;
    group.ReadFixed(mSalvoDelay, -1.0f, fSalvoDelay, 15);
    if (mState == CHARGE)
    {
        mStateLimit = static_cast<const WeaponCannonClass*>(mClass)->mMaxPressedTime;
    }
    else if (mState == FIRE || mState == FIRE2)
    {
        group.ReadFixed(mStateLimit,
            static_cast<const WeaponCannonClass*>(mClass)->mShotDelayMin,
            static_cast<const WeaponCannonClass*>(mClass)->mShotDelayMax, 6);
    }
    else if (mState == RELOAD)
    {
        mStateLimit = static_cast<const WeaponCannonClass*>(mClass)->mReloadTime;
    }
}

void WeaponDisguise::Write(NetPktGroup& group)
{
    Weapon::Write(group);
    group.WriteBits(m_eState, 1);
}

void WeaponDisguise::Read(NetPktGroup& group)
{
    Weapon::Read(group);
    unsigned int uState = 0;
    group.ReadBits(uState, 1);
    DISGUISE_STATE eState = (DISGUISE_STATE)uState;
    if (eState == m_eState)
    {
        return;
    }
    if (m_eState == STATE_ON)
    {
        if (eState != STATE_ON)
        {
            StartDroppingDisguise();
        }
        if (eState == STATE_OFF)
        {
            FinishDroppingDisguise();
            m_eState = eState;
            return;
        }
    }
    else if (m_eState == STATE_OFF)
    {
        if (eState != STATE_OFF)
        {
            StartRaisingDisguise();
        }
        if (eState == STATE_ON)
        {
            FinishRaisingDisguise();
        }
    }
    m_eState = eState;
}

void WeaponMelee::Write(NetPktGroup& group)
{
    Weapon::Write(group);
    group.WriteBits(m_eComboState, 5);
    group.WriteBits(m_bAnimatedMove, 1);
    group.WriteBits(m_bLightsaberOn, 1);
    group.WriteBits(m_bLightsaberSoundOn, 1);
    group.WriteBits(m_uiTrailOnMask, 4);
    group.WriteBits(m_uiLightsaberOnMask, 4);
    group.WriteBits(m_uiLightsaberWasOnMask, 4);
    group.WriteBits(m_uiLightsaberSoundOnMask, 4);
}

void WeaponMelee::Read(NetPktGroup& group)
{
    Weapon::Read(group);
    unsigned int uComboState = 0;
    unsigned int uValue = 0;
    group.ReadBits(uComboState, 5);
    group.ReadBits(uValue, 1);
    SetNetworkState((ComboState)uComboState, uValue != 0);
    group.ReadBits(uValue, 1);
    m_bLightsaberOn = uValue;
    group.ReadBits(uValue, 1);
    m_bLightsaberSoundOn = uValue;
    group.ReadBits(uValue, 4);
    m_uiTrailOnMask = uValue;
    group.ReadBits(uValue, 4);
    m_uiLightsaberOnMask = uValue;
    group.ReadBits(uValue, 4);
    m_uiLightsaberWasOnMask = uValue;
    group.ReadBits(uValue, 4);
    m_uiLightsaberSoundOnMask = uValue;
}

void WeaponMeleeThrow::Write(NetPktGroup& group)
{
    Weapon::Write(group);
    group.WriteBits(m_bFired, 1);
    group.WriteBits(m_bThrow, 1);
    group.WriteBits(m_bReturnedThisFrame, 1);
}

void WeaponMeleeThrow::Read(NetPktGroup& group)
{
    Weapon::Read(group);
    unsigned int uValue;
    group.ReadBits(uValue, 1);
    m_bFired = uValue;
    group.ReadBits(uValue, 1);
    m_bThrow = uValue;
    group.ReadBits(uValue, 1);
    m_bReturnedThisFrame = uValue;
}

void WeaponDispenser::Write(NetPktGroup& group)
{
    Weapon::Write(group);
    group.Write(mFired != 0);
    group.Write(mNetFiredFlag != 0);
    group.WriteFixed(mStrength, 0.0f, 1.0f, 8);
}

void WeaponDispenser::Read(NetPktGroup& group)
{
    bool bBusy = IsBusy();
    Weapon::Read(group);
    unsigned int uValue;
    group.Read(mFired);
    group.ReadBits(uValue, 1);
    if (!mFiredFlag && uValue && !bBusy)
    {
        mFiredFlag = 1;
    }
    group.ReadFixed(mStrength, 0.0f, 1.0f, 8);
}

void WeaponGrenade::Write(NetPktGroup& group)
{
    Weapon::Write(group);
    group.Write(mFired != 0);
    group.Write(mNetFiredFlag != 0);
    group.WriteFixed(mStrength, 0.0f, 1.0f, 8);
}

void WeaponGrenade::Read(NetPktGroup& group)
{
    bool bBusy = IsBusy();
    Weapon::Read(group);
    group.Read(mFired);
    bool fired;
    group.Read(fired);
    if (!mFiredFlag && fired && !bBusy)
    {
        mFiredFlag = 1;
    }
    group.ReadFixed(mStrength, 0.0f, 1.0f, 8);

    if (mState == CHARGE)
    {
        const WeaponGrenadeClass* pClass = (const WeaponGrenadeClass*)mClass;
        mStateLimit = pClass->mMaxPressedTime;
    }
    else if (mState == FIRE || mState == FIRE2)
    {
        int iIndex = (m_iSoldierState == 2) ? 2 : mState - 1;
        const WeaponGrenadeClass* pClass = (const WeaponGrenadeClass*)mClass;
        mStateLimit = pClass->mInitialSalvoDelay[iIndex] + pClass->mShotDelay;
    }
    else if (mState == RELOAD)
    {
        const WeaponGrenadeClass* pClass = (const WeaponGrenadeClass*)mClass;
        mStateLimit = pClass->mReloadTime;
    }
}

void WeaponInvisibility::Write(NetPktGroup& group)
{
    Weapon::Write(group);
    group.Write(mFired != 0);
    group.Write(m_bInvisibilityActive != 0);
}

void WeaponInvisibility::Read(NetPktGroup& group)
{
    Weapon::Read(group);
    group.Read(mFired);
    group.Read(m_bInvisibilityActive);
    if (mState == FIRE)
    {
        mStateLimit = ((const WeaponInvisibilityClass*)mClass)->mInitialSalvoDelay;
    }
}

void WeaponLaser::Write(NetPktGroup& group)
{
    Weapon::Write(group);
    group.WriteFixed(mSalvoTimer, 0.0f, ((const WeaponLaserClass*)mClass)->mSalvoTime, 6);
}

void WeaponLaser::Read(NetPktGroup& group)
{
    Weapon::Read(group);
    group.ReadFixed(mSalvoTimer, 0.0f, ((const WeaponLaserClass*)mClass)->mSalvoTime, 6);
}

void WeaponLauncher::Write(NetPktGroup& group)
{
    WeaponCannon::Write(group);
    group.Write(mLocked != 0);
}

void WeaponLauncher::Read(NetPktGroup& group)
{
    WeaponCannon::Read(group);
    group.Read(mLocked);
    if (mState == CHARGE)
    {
        mStateLimit = ((const WeaponLauncherClass*)mClass)->mLockTime;
    }
}

void WeaponTowCable::Write(NetPktGroup& group)
{
    WeaponCannon::Write(group);
}

void WeaponTowCable::Read(NetPktGroup& group)
{
    WeaponCannon::Read(group);
}

void WeaponGrapplingHook::Write(NetPktGroup& group)
{
    WeaponCannon::Write(group);
}

void WeaponGrapplingHook::Read(NetPktGroup& group)
{
    WeaponCannon::Read(group);
}

void WeaponDetonator::Write(NetPktGroup& group)
{
    WeaponDispenser::Write(group);
}

void WeaponDetonator::Read(NetPktGroup& group)
{
    WeaponDispenser::Read(group);
}

void WeaponRemote::Write(NetPktGroup& group)
{
    WeaponDispenser::Write(group);
    if (GameObject* pItem = mItem)
    {
        group.WriteBits(1, 1);
        const unsigned int id = GetUniqObjectId(pItem);
        group.WriteBits(id, GetUniqObjectBits());
        return;
    }
    group.WriteBits(0, 1);
}

void WeaponRemote::Read(NetPktGroup& group)
{
    WeaponDispenser::Read(group);
    unsigned int uHasItem = 0;
    group.ReadBits(uHasItem, 1);
    mItem = 0;
    if (uHasItem)
    {
        unsigned int uId = 0;
        group.ReadBits(uId, GetUniqObjectBits());
        if (GameObject* pItem = FindClientObject(uId))
        {
            mItem = pItem;
        }
    }
}

void WeaponAreaEffect::Write(NetPktGroup& group)
{
    Weapon::Write(group);
    if (mState == FIRE)
    {
        group.Write(m_bFired != 0);
        if (((const WeaponAreaEffectClass*)mClass)->m_eFireType == 1 && m_bFired)
        {
            group.Write(m_iNumTargets > 0);
        }
    }
}

void WeaponAreaEffect::Read(NetPktGroup& group)
{
    Weapon::Read(group);
    if (mState == FIRE)
    {
        unsigned int uValue;
        group.Read(m_bFired);
        if (((const WeaponAreaEffectClass*)mClass)->m_eFireType == 1 && m_bFired)
        {
            group.ReadBits(uValue, 1);
            m_iNumTargets = uValue != 0;
        }
    }
}

extern bool netOnTurn;
extern bool netFrameLock;
extern bool netIsLastLocalTurn;

static const float EPSILON = 0.0001f;

static PblMatrix sTempMatrix;

const PblMatrix& EntitySoldier::GetSmoothedMatrix() const
{
    if (NetGame::IsEnabled() && mNetUniqueId != -1 && NetGame::IsClient())
    {
        if (netOnTurn || mNetUniqueId < 0 || netFrameLock)
        {
            return NetPredict::GetSmoothInfo(mNetUniqueId).GetRenderMatrix();
        }
        gameObjectInterpolator.GetMatrix(mNetUniqueId, sTempMatrix);
        return sTempMatrix;
    }
    return mMatrix;
}

bool EntitySoldier::Smooth(float fDeltaTime) const
{
    if (!NetGame::IsEnabled() || (NetGame::IsHost() && NetGame::IsOneWorld()))
    {
        return true;
    }
    if (!NetGame::IsClient() || mNetUniqueId == -1)
    {
        return false;
    }
    if (fDeltaTime == EPSILON)
    {
        return true;
    }

    SmoothInfo& info = NetPredict::GetSmoothInfo(mNetUniqueId);

    const bool threadActive = const_cast<EntitySoldier*>(this)->IsThreadActive();
    info.SetMat(mMatrix, threadActive ? 10.0f : 0.0f, threadActive ? 200.0f : 0.0f);
    return netIsLastLocalTurn;
}

void EntityPathFollower::WriteObject(NetPktGroup& group, NetObjState* pState, float fMinSpeed, float fMaxSpeed)
{
    group.Write(mPath != 0);
    if (mPath)
    {
        unsigned int uPath = 0;
        for (PblList<EntityPath>::Itor it(EntityPath::GetPathList()); (EntityPath*)it && (EntityPath*)it != mPath; ++it)
        {
            ++uPath;
        }
        group.WriteBits(uPath, 8);
        group.WriteBits(mIndex, 8);
    }
    group.WriteFixed(mT, 0.0f, 1.01f, 16);
    group.WriteBits(mSetPoints, 4);
    for (unsigned char i = 0; i < 4; ++i)
    {
        if (mSetPoints & (1 << i))
        {
            WritePositionVector(group, mPathSpline.GetControlPoints()[i]);
        }
    }
    group.Write(mDirection == 1);
    group.WriteFixed(mCurSpeed, fMinSpeed, fMaxSpeed, 16);
}

void EntityPathFollower::ReadObject(NetPktGroup& group, NetObjState* pState, float fMinSpeed, float fMaxSpeed)
{
    unsigned int uValue;
    bool hasPath;
    group.Read(hasPath);
    if (hasPath)
    {
        uValue = 0;
        group.ReadBits(uValue, 8);
        unsigned int uPath = 0;
        for (PblList<EntityPath>::Itor it(EntityPath::GetPathList()); (EntityPath*)it; ++it, ++uPath)
        {
            if (uPath == uValue)
            {
                mPath = it;
                break;
            }
        }
        group.ReadBits(uValue, 8);
        mIndex = uValue;
    }
    else
    {
        mPath = 0;
    }
    group.ReadFixed(mT, 0.0f, 1.01f, 16);
    group.ReadBits(uValue, 4);
    mSetPoints = (unsigned char)uValue;
    for (unsigned char i = 0; i < 4; ++i)
    {
        if (mSetPoints & (1 << i))
        {
            ReadPositionVector(group, mPathSpline.GetControlPoints()[i]);
        }
    }
    bool forward;
    group.Read(forward);
    mDirection = forward ? 1 : -1;
    group.ReadFixed(mCurSpeed, fMinSpeed, fMaxSpeed, 16);
}

const PblMatrix& EntityWalker::GetSmoothedMatrix() const
{
    if (NetGame::IsEnabled() && mNetUniqueId != -1 && NetGame::IsClient())
    {
        return NetPredict::GetSmoothInfo(mNetUniqueId).GetRenderMatrix();
    }
    return mMatrix;
}

bool EntityWalker::Smooth(float fDeltaTime) const
{
    if (!NetGame::IsEnabled() || (NetGame::IsHost() && NetGame::IsOneWorld()))
    {
        return true;
    }
    if (!NetGame::IsClient() || mNetUniqueId == -1)
    {
        return false;
    }
    if (fDeltaTime == EPSILON)
    {
        return true;
    }

    SmoothInfo& info = NetPredict::GetSmoothInfo(mNetUniqueId);
    info.mPlayerId = GetPlayerId();
    info.SetMat(mMatrix, 10.0f, 100.0f);
    return netIsLastLocalTurn;
}

const PblMatrix& EntityDroideka::GetSmoothedMatrix() const
{
    if (NetGame::IsEnabled() && mNetUniqueId != -1 && NetGame::IsClient())
    {
        return NetPredict::GetSmoothInfo(mNetUniqueId).GetRenderMatrix();
    }
    return mMatrix;
}

bool EntityDroideka::Smooth(float fDeltaTime) const
{
    if (!NetGame::IsEnabled() || (NetGame::IsHost() && NetGame::IsOneWorld()))
    {
        return true;
    }
    if (!NetGame::IsClient() || mNetUniqueId == -1)
    {
        return false;
    }
    if (fDeltaTime == EPSILON)
    {
        return true;
    }

    SmoothInfo& info = NetPredict::GetSmoothInfo(mNetUniqueId);
    info.mPlayerId = GetPlayerId();
    info.SetMat(mMatrix, 10.0f, 200.0f);
    return netIsLastLocalTurn;
}

bool EntityDroid::Smooth(float fDeltaTime) const
{
    const EntityDroid* pDroid = (const EntityDroid*)this;
    if (!NetGame::IsEnabled() || (NetGame::IsHost() && NetGame::IsOneWorld()))
    {
        return true;
    }
    if (!NetGame::IsClient() || pDroid->mNetUniqueId == -1)
    {
        return false;
    }
    if (fDeltaTime == EPSILON)
    {
        return true;
    }

    SmoothInfo& info = NetPredict::GetSmoothInfo(pDroid->mNetUniqueId);
    info.mPlayerId = pDroid->GetPlayerId();
    info.SetMat(pDroid->mMatrix, 10.0f, 200.0f);
    return netIsLastLocalTurn;
}

const PblMatrix& EntityHover::GetSmoothedMatrix() const
{
    if (NetGame::IsEnabled() && mNetUniqueId != -1 && NetGame::IsClient())
    {
        return NetPredict::GetSmoothInfo(mNetUniqueId).GetRenderMatrix();
    }
    return mMatrix;
}

bool EntityHover::Smooth(float fDeltaTime) const
{
    if (!NetGame::IsEnabled() || (NetGame::IsHost() && NetGame::IsOneWorld()))
    {
        return true;
    }
    if (!NetGame::IsClient() || mNetUniqueId == -1)
    {
        return false;
    }
    if (fDeltaTime == EPSILON)
    {
        return true;
    }

    SmoothInfo& info = NetPredict::GetSmoothInfo(mNetUniqueId);
    info.mPlayerId = GetPlayerId();
    info.mVelocity = mVelocity;
    info.mOmega = mOmega;
    info.SetMat(mMatrix, 10.0f, 200.0f);
    return netIsLastLocalTurn;
}

const PblMatrix& EntityFlyer::GetSmoothedMatrix() const
{
    if (NetGame::IsEnabled() && mNetUniqueId != -1 && NetGame::IsClient())
    {
        return NetPredict::GetSmoothInfo(mNetUniqueId).GetRenderMatrix();
    }
    return mMatrix;
}

bool EntityFlyer::Smooth(float fDeltaTime) const
{
    if (!NetGame::IsEnabled() || (NetGame::IsHost() && NetGame::IsOneWorld()))
    {
        return true;
    }
    if (!NetGame::IsClient() || mNetUniqueId == -1)
    {
        return false;
    }
    if (fDeltaTime == EPSILON)
    {
        return true;
    }

    SmoothInfo& info = NetPredict::GetSmoothInfo(mNetUniqueId);
    info.mPlayerId = GetPlayerId();
    info.mVelocity = mVelocity;
    info.mOmega = mOmega;
    info.SetMat(mMatrix, 10.0f, 100.0f);
    return netIsLastLocalTurn;
}

void PerformSafeRemove(CollisionObject* pObject);

bool CollisionManager::DeactivateItem(CollisionObject* pObject)
{
    return sInstance->I_DeactivateItem(pObject);
}

void GameObject::WriteCreate(NetPktGroup&) {}

void GameObject::ReadCreate(NetPktGroup&) {}

void GameObject::WriteObject(NetPktGroup&, NetObjState*) {}

void GameObject::ReadObject(NetPktGroup&, NetObjState*) {}

void GameObject::ResetObject() {}

void GameObject::SkipReadObject(NetObjState*) {}

GameObject* GameObject::AddToClient()
{
    return netIsOneWorld ? this : 0;
}

void GameObject::AddSends(void (*)(GameObject*, int), int) {}

void EntitySoldier::SkipReadObject(NetObjState*) {}

void GameObject::WriteLateState(NetPktGroup& group)
{
    WriteMatrix(group, GetMatrix());
}

void GameObject::ReadLateState(NetPktGroup& group)
{
    PblMatrix matrix;
    ReadMatrix(group, matrix);
    SetMatrix(matrix);
}

void __fastcall PropagateTeam(Character* pCharacter, int iTeam)
{
    if (pCharacter && pCharacter->mTeamNumber != iTeam)
    {
        pCharacter->SelectTeam(iTeam);
    }
}

void AddNetCollision(CollisionObject* pObject);

void EntityProp::AddToClient()
{
    GameObject* pObject = (GameObject*)this;
    Deactivate();
    NetGame::EnterClient();
    Activate();
    AddNetCollision(pObject ? static_cast<CollisionObject*>(pObject) : 0);
    pObject->BuildEffects();
    NetGame::LeaveClient();
}

void EntityFlyer::Move(const PblMatrix& matrix)
{
    SetMatrix(matrix);
    RemoveFromScene();
    AddToScene();
}

void EntityDroideka::Move(const PblMatrix& matrix)
{
    SetMatrix(matrix);
    RemoveFromScene();
    AddToScene();
}

void WriteSwitch(NetPktGroup& group, float value)
{
    WriteFixed(switchConvert, group, value);
}

void ReadSwitch(NetPktGroup& group, float& value)
{
    ReadFixed(switchConvert, group, value);
}

void WriteJetFuel(NetPktGroup& group, float value)
{
    WriteFixed(jetFuelConvert, group, value);
}

void ReadJetFuel(NetPktGroup& group, float& value)
{
    ReadFixed(jetFuelConvert, group, value);
}

void EntitySoldier::AddSends(void (*send)(GameObject*, int), int depth)
{
    if (GetPlayerId() != NetGame::GetCurDst() || !mCtrl)
    {
        return;
    }

    if (mReticuleTarget[0])
    {
        send(const_cast<GameObject*>((const GameObject*)mReticuleTarget[0]), depth + 1);
    }

    if (mTargetLockedObj)
    {
        send(mTargetLockedObj, depth + 1);
    }
}

void EntityDroideka::AddSends(void (*send)(GameObject*, int), int depth)
{
    if (GetPlayerId() != NetGame::GetCurDst() || !mCtrl)
    {
        return;
    }

    if (mReticuleTarget[0])
    {
        send(const_cast<GameObject*>((const GameObject*)mReticuleTarget[0]), depth + 1);
    }
}

void ReadDamageOwner(NetPktGroup& group, DamageOwner& owner);
void ReadPositionVector(NetPktGroup& group, PblVector3& value);

void EntityFlyer::WriteObject(NetPktGroup& group, NetObjState* pState)
{
    const int clientId = NetGame::GetCurDst();
    const PblMatrix& matrix = GetMatrix();
    if (!NetGame::IsFullState())
    {
        SetNetLOD(ComputeNetLOD(matrix.GetTranslation(), mPlayerId));
        WriteNetLOD(group);
    }
    WriteMatrix(group, matrix);
    group.WriteBits(mState, 3);
    group.WriteBits(mTeam, 2);
    group.WriteBits(mPerceivedTeam, 2);
    if (mPilot)
    {
        Trackable* pTrackable = static_cast<Trackable*>(mPilot);
        AddSendLate(pTrackable->GetGameObject(), this);
    }
    group.WriteFixed(mCurHealth, 0.0f, mMaxHealth, 11);
    group.WriteBits(mIsAlive ? 1u : 0u, 1);
    if (mMaxShield > 0.0f)
    {
        group.WriteFixed(mCurShield, 0.0f, mMaxShield, 11);
        group.WriteBits(mIsShielded ? 1u : 0u, 1);
    }
    WritePilots(group, this);
    if (mState != LANDED)
    {
        group.Write(mBoost);
        WriteVelocity(group, mVelocity,
                   mClass->mMaxFlyerSpeed > mClass->mBoostFlyerSpeed ? mClass->mMaxFlyerSpeed
                                                                     : mClass->mBoostFlyerSpeed, -1);
        WriteVelocity(group, mOmega,
                   mClass->mMaxCrashRollRate > 5.0f ? mClass->mMaxCrashRollRate : 5.0f, -1);
        group.WriteFixed(mBankPitchAngle, -PblMath::fTwoPi, PblMath::fTwoPi, 16);
        group.WriteFixed(mBankRollAngle, -10.210176467895508f, 10.210176467895508f, 16);
        WriteUnitScalar(group, mFlightRatio);
        mEnergyBar.Write(group);
        group.WriteFixed(mSetSpeed, mClass->mMinFlyerSpeed > 0.0f ? 0.0f : mClass->mMinFlyerSpeed,
                         mClass->mMaxFlyerSpeed > mClass->mBoostFlyerSpeed ? mClass->mMaxFlyerSpeed
                                                                           : mClass->mBoostFlyerSpeed, 16);
        group.WriteFixed(mSetStrafe, -mClass->mStrafeSpeed - 30.0f, mClass->mStrafeSpeed + 30.0f, 16);
        group.WriteFixed(mSetStrafeVertical, -mClass->mStrafeSpeed - 30.0f,
                         mClass->mStrafeSpeed + 30.0f, 16);
        group.WriteFixed(mWorldRoll, -1.0f, 1.0f, 16);
        group.WriteFixed(mAutoLevelingAllowed, 0.0f, 15.0f, 16);
        WriteThrust(group, mPitchControllerPrevUpdate);
        WriteThrust(group, mTurnControllerPrevUpdate);
        group.WriteFixed(mTrick, -1.0f, 1.0f, 9);
        group.WriteBits(*(const unsigned int*)&mTrickDoubleclick, 32);
        group.Write(mInRoll);
        group.Write(mInFlip);
        WriteAngle(group, mRoll);
        group.WriteFixed(mRollTarget, -13.35176944732666f, 13.35176944732666f, 16);
        group.WriteFixed(mSideRoll.x, -1.0f, 1.0f, 16);
        group.WriteFixed(mSideRoll.y, -1.0f, 1.0f, 16);
        if (mInFlip)
        {
            WriteAngle(group, mFlip);
            WriteAngle(group, mFlipTarget);
        }
        if (mPlayerId < 0)
        {
            group.Write(mFollowingPath);
            group.WriteFixed(mAIEng.ai.mFreeFlyTime, 0.0f, mClass->mFreeFlyTime + 1.0f, 16);
            EntityPathFollower::WriteObject(
                group, pState, mClass->mMinFlyerSpeed > 0.0f ? 0.0f : mClass->mMinFlyerSpeed,
                mClass->mBoostFlyerSpeed > 0.0f ? mClass->mBoostFlyerSpeed : mClass->mMaxFlyerSpeed);
        }
        WriteThrust(group, mControlMove);
        WriteThrust(group, mControlStrafe);
        WriteThrust(group, mControlTurn);
        WriteThrust(group, mControlPitch);
        group.WriteFixed(mPitchBuildup, -1.0f, 1.0f, 10);
        if (mPlayerId >= 0)
        {
            WriteThrust(group, mTurnBuildup);
            group.Write(mTargetInfo.mIsAiming);
            if (NetGame::IsFullState() || NetGame::IsLocalTo(clientId, mPlayerId))
            {
                WriteTrigger(group, &mControlSprint);
                WriteTrigger(group, &mControlThrustFwd);
                if (mWeapon[0])
                {
                    WriteWeapon(group, mWeapon[0]);
                }
                if (mWeapon[1])
                {
                    WriteWeapon(group, mWeapon[1]);
                }
                if (mCharacter)
                {
                    mCharacter->Write(group);
                }
            }
            if (mTargetLockedObj &&
                (IsNeverDies(mTargetLockedObj->GetEntityType()) ||
                 GetUniqObjectId(mTargetLockedObj) != 63))
            {
                group.WriteBits(1, 1);
                WriteObjectPtr(group, mTargetLockedObj);
            }
            else
            {
                group.WriteBits(0, 1);
            }
        }
        for (int i = 0; i < mNumTurrets; ++i)
        {
            mTurret[i]->Write(group);
        }
    }
    SetNetLOD(0);
}

void EntityFlyer::ReadObject(NetPktGroup& group, NetObjState* pState)
{
    if (!NetGame::IsFullState())
    {
        ReadNetLOD(group);
    }
    PblMatrix matrix;
    ReadMatrix(group, matrix);
    Move(matrix);
    const PblVector3& position = GetPosition();
    memcpy(&mLastPosition, &position, sizeof(position));
    unsigned int value;
    group.ReadBits(value, 3);
    mState = (State)value;
    group.ReadBits(value, 2);
    SetTeam(value);
    group.ReadBits(value, 2);
    mPerceivedTeam = value;
    float health;
    group.ReadFixed(health, 0.0f, mMaxHealth, 11);
    SetCurHealth(health, true, 0);
    group.ReadBits(value, 1);
    mIsAlive = value;
    if (mMaxShield > 0.0f)
    {
        group.ReadFixed(mCurShield, 0.0f, mMaxShield, 11);
        group.ReadBits(value, 1);
        mIsShielded = value;
    }
    ReadPilots(group, this);
    if (mState != LANDED)
    {
        group.ReadBits(value, 1);
        mBoost = value != 0;
        ReadVelocity(group, mVelocity,
                   mClass->mMaxFlyerSpeed > mClass->mBoostFlyerSpeed ? mClass->mMaxFlyerSpeed
                                                                     : mClass->mBoostFlyerSpeed, -1);
        ReadVelocity(group, mOmega,
                   mClass->mMaxCrashRollRate > 5.0f ? mClass->mMaxCrashRollRate : 5.0f, -1);
        group.ReadFixed(mBankPitchAngle, -PblMath::fTwoPi, PblMath::fTwoPi, 16);
        group.ReadFixed(mBankRollAngle, -10.210176467895508f, 10.210176467895508f, 16);
        ReadUnitScalar(group, mFlightRatio);
        mEnergyBar.Read(group);
        group.ReadFixed(mSetSpeed, mClass->mMinFlyerSpeed > 0.0f ? 0.0f : mClass->mMinFlyerSpeed,
                        mClass->mMaxFlyerSpeed > mClass->mBoostFlyerSpeed ? mClass->mMaxFlyerSpeed
                                                                          : mClass->mBoostFlyerSpeed, 16);
        group.ReadFixed(mSetStrafe, -mClass->mStrafeSpeed - 30.0f, mClass->mStrafeSpeed + 30.0f, 16);
        group.ReadFixed(mSetStrafeVertical, -mClass->mStrafeSpeed - 30.0f,
                        mClass->mStrafeSpeed + 30.0f, 16);
        group.ReadFixed(mWorldRoll, -1.0f, 1.0f, 16);
        group.ReadFixed(mAutoLevelingAllowed, 0.0f, 15.0f, 16);
        ReadThrust(group, mPitchControllerPrevUpdate);
        ReadThrust(group, mTurnControllerPrevUpdate);
        group.ReadFixed(mTrick, -1.0f, 1.0f, 9);
        group.ReadBits(*(unsigned int*)&mTrickDoubleclick, 32);
        bool inRoll;
        group.Read(inRoll);
        mInRoll = inRoll;
        bool inFlip;
        group.Read(inFlip);
        mInFlip = inFlip;
        ReadAngle(group, mRoll);
        group.ReadFixed(mRollTarget, -13.35176944732666f, 13.35176944732666f, 16);
        float side;
        group.ReadFixed(side, -1.0f, 1.0f, 16);
        mSideRoll.x = side;
        group.ReadFixed(side, -1.0f, 1.0f, 16);
        mSideRoll.y = side;
        mSideRoll.z = 0.0f;
        if (mInFlip)
        {
            ReadAngle(group, mFlip);
            ReadAngle(group, mFlipTarget);
        }
        else
        {
            mFlip = 0.0f;
            mFlipTarget = 0.0f;
        }
        if (mPlayerId < 0)
        {
            bool followingPath;
            group.Read(followingPath);
            mFollowingPath = followingPath;
            group.ReadFixed(mAIEng.ai.mFreeFlyTime, 0.0f, mClass->mFreeFlyTime + 1.0f, 16);
            EntityPathFollower::ReadObject(
                group, pState, mClass->mMinFlyerSpeed > 0.0f ? 0.0f : mClass->mMinFlyerSpeed,
                mClass->mBoostFlyerSpeed > 0.0f ? mClass->mBoostFlyerSpeed : mClass->mMaxFlyerSpeed);
        }
        float fVal;
        ReadThrust(group, fVal);
        SetThrust(fVal);
        ReadThrust(group, fVal);
        SetStrafe(fVal);
        ReadThrust(group, fVal);
        SetTurn(fVal);
        ReadThrust(group, fVal);
        SetPitch(fVal);
        group.ReadFixed(mPitchBuildup, -1.0f, 1.0f, 10);
        if (mPlayerId >= 0)
        {
            ReadThrust(group, mTurnBuildup);
            group.Read(mTargetInfo.mIsAiming);
            if (NetGame::IsFullState() || NetGame::GetJoystickIndex(mPlayerId) >= 0)
            {
                ReadTrigger(group, &mControlSprint);
                ReadTrigger(group, &mControlThrustFwd);
                if (mWeapon[0])
                {
                    ReadWeapon(group, mWeapon[0]);
                }
                if (mWeapon[1])
                {
                    ReadWeapon(group, mWeapon[1]);
                }
                if (mCharacter)
                {
                    mCharacter->Read(group);
                }
            }
            bool hasTarget;
            group.Read(hasTarget);
            SetTargetLockedObj(hasTarget ? ReadObjectPtr(group) : 0);
        }
        for (int i = 0; i < mNumTurrets; ++i)
        {
            mTurret[i]->Read(group);
        }
    }
    SetNetLOD(0);
}

void EntityFlyer::WriteLateState(NetPktGroup& group)
{
    WriteMatrix(group, GetMatrix());
    group.WriteBits(mState, 3);
    group.WriteFixed(mCurHealth, 0.0f, mMaxHealth, 11);
    group.WriteBits(mIsAlive ? 1u : 0u, 1);
    if (mMaxShield > 0.0f)
    {
        group.WriteFixed(mCurShield, 0.0f, mMaxShield, 11);
        group.WriteBits(mIsShielded ? 1u : 0u, 1);
    }
    if (mState == LANDED)
    {
        return;
    }
    WriteVelocity(group, mVelocity,
               mClass->mMaxFlyerSpeed > mClass->mBoostFlyerSpeed ? mClass->mMaxFlyerSpeed
                                                                 : mClass->mBoostFlyerSpeed, -1);
    WriteVelocity(group, mOmega,
               mClass->mMaxCrashRollRate > 5.0f ? mClass->mMaxCrashRollRate : 5.0f, -1);
    group.WriteFixed(mBankPitchAngle, -PblMath::fTwoPi, PblMath::fTwoPi, 16);
    group.WriteFixed(mBankRollAngle, -10.210176467895508f, 10.210176467895508f, 16);
    WriteUnitScalar(group, mFlightRatio);
    mEnergyBar.Write(group);
    group.WriteFixed(mSetSpeed, mClass->mMinFlyerSpeed > 0.0f ? 0.0f : mClass->mMinFlyerSpeed,
                     mClass->mMaxFlyerSpeed > mClass->mBoostFlyerSpeed ? mClass->mMaxFlyerSpeed
                                                                       : mClass->mBoostFlyerSpeed, 16);
    group.WriteFixed(mSetStrafe, -mClass->mStrafeSpeed - 30.0f, mClass->mStrafeSpeed + 30.0f, 16);
    group.WriteFixed(mSetStrafeVertical, -mClass->mStrafeSpeed - 30.0f,
                     mClass->mStrafeSpeed + 30.0f, 16);
    group.WriteFixed(mWorldRoll, -1.0f, 1.0f, 16);
    group.WriteFixed(mAutoLevelingAllowed, 0.0f, 15.0f, 16);
    WriteThrust(group, mPitchControllerPrevUpdate);
    WriteThrust(group, mTurnControllerPrevUpdate);
    group.WriteFixed(mTrick, -1.0f, 1.0f, 9);
    group.WriteBits(*(const unsigned int*)&mTrickDoubleclick, 32);
    group.Write(mInRoll);
    group.Write(mInFlip);
    WriteAngle(group, mRoll);
    group.WriteFixed(mRollTarget, -13.35176944732666f, 13.35176944732666f, 16);
    group.WriteFixed(mSideRoll.x, -1.0f, 1.0f, 16);
    group.WriteFixed(mSideRoll.y, -1.0f, 1.0f, 16);
    if (mInFlip)
    {
        WriteAngle(group, mFlip);
        WriteAngle(group, mFlipTarget);
    }
    WriteThrust(group, mControlMove);
    WriteThrust(group, mControlStrafe);
    WriteThrust(group, mControlTurn);
    WriteThrust(group, mControlPitch);
    WriteThrust(group, mTurnBuildup);
    group.Write(mTargetInfo.mIsAiming);
    for (int i = 0; i < mNumTurrets; ++i)
    {
        ((MountedTurret&)(*mTurret[i])).WriteLateState(group);
    }
}

void EntityFlyer::ReadLateState(NetPktGroup& group)
{
    PblMatrix matrix;
    ReadMatrix(group, matrix);
    Move(matrix);
    const PblVector3& position = GetPosition();
    memcpy(&mLastPosition, &position, sizeof(position));
    unsigned int value;
    group.ReadBits(value, 3);
    mState = (State)value;
    float health;
    group.ReadFixed(health, 0.0f, mMaxHealth, 11);
    SetCurHealth(health, true, 0);
    group.ReadBits(value, 1);
    mIsAlive = value;
    if (mMaxShield > 0.0f)
    {
        group.ReadFixed(mCurShield, 0.0f, mMaxShield, 11);
        group.ReadBits(value, 1);
        mIsShielded = value;
    }
    if (mState == LANDED)
    {
        return;
    }
    ReadVelocity(group, mVelocity,
               mClass->mMaxFlyerSpeed > mClass->mBoostFlyerSpeed ? mClass->mMaxFlyerSpeed
                                                                 : mClass->mBoostFlyerSpeed, -1);
    ReadVelocity(group, mOmega,
               mClass->mMaxCrashRollRate > 5.0f ? mClass->mMaxCrashRollRate : 5.0f, -1);
    group.ReadFixed(mBankPitchAngle, -PblMath::fTwoPi, PblMath::fTwoPi, 16);
    group.ReadFixed(mBankRollAngle, -10.210176467895508f, 10.210176467895508f, 16);
    ReadUnitScalar(group, mFlightRatio);
    mEnergyBar.Read(group);
    group.ReadFixed(mSetSpeed, mClass->mMinFlyerSpeed > 0.0f ? 0.0f : mClass->mMinFlyerSpeed,
                    mClass->mMaxFlyerSpeed > mClass->mBoostFlyerSpeed ? mClass->mMaxFlyerSpeed
                                                                      : mClass->mBoostFlyerSpeed, 16);
    group.ReadFixed(mSetStrafe, -mClass->mStrafeSpeed - 30.0f, mClass->mStrafeSpeed + 30.0f, 16);
    group.ReadFixed(mSetStrafeVertical, -mClass->mStrafeSpeed - 30.0f,
                    mClass->mStrafeSpeed + 30.0f, 16);
    group.ReadFixed(mWorldRoll, -1.0f, 1.0f, 16);
    group.ReadFixed(mAutoLevelingAllowed, 0.0f, 15.0f, 16);
    ReadThrust(group, mPitchControllerPrevUpdate);
    ReadThrust(group, mTurnControllerPrevUpdate);
    group.ReadFixed(mTrick, -1.0f, 1.0f, 9);
    group.ReadBits(*(unsigned int*)&mTrickDoubleclick, 32);
    bool inRoll;
    group.Read(inRoll);
    mInRoll = inRoll;
    bool inFlip;
    group.Read(inFlip);
    mInFlip = inFlip;
    ReadAngle(group, mRoll);
    group.ReadFixed(mRollTarget, -13.35176944732666f, 13.35176944732666f, 16);
    float side;
    group.ReadFixed(side, -1.0f, 1.0f, 16);
    mSideRoll.x = side;
    group.ReadFixed(side, -1.0f, 1.0f, 16);
    mSideRoll.y = side;
    mSideRoll.z = 0.0f;
    if (mInFlip)
    {
        ReadAngle(group, mFlip);
        ReadAngle(group, mFlipTarget);
    }
    else
    {
        mFlip = 0.0f;
        mFlipTarget = 0.0f;
    }
    float fVal;
    ReadThrust(group, fVal);
    SetThrust(fVal);
    ReadThrust(group, fVal);
    SetStrafe(fVal);
    ReadThrust(group, fVal);
    SetTurn(fVal);
    ReadThrust(group, fVal);
    SetPitch(fVal);
    ReadThrust(group, mTurnBuildup);
    group.Read(mTargetInfo.mIsAiming);
    for (int i = 0; i < mNumTurrets; ++i)
    {
        ((MountedTurret&)(*mTurret[i])).ReadLateState(group);
    }
}

void EntityDroideka::ReadObject(NetPktGroup& group, NetObjState*)
{
    if (!NetGame::IsFullState())
    {
        ReadNetLOD(group);
    }
    unsigned int value;
    bool hasController;
    group.Read(hasController);
    if (!hasController)
    {
        if (mCtrl)
        {
            ClearControllable();
            ReleaseController();
        }
    }
    else if (!mCtrl)
    {
        ClearControllable();
        SetupController();
    }
    PblMatrix matrix;
    ReadMatrix(group, matrix);
    Move(matrix);
    const PblVector3& position = GetPosition();
    memcpy(&mLastPosition, &position, sizeof(position));
    ReadVelocity(group, mVelocity, 5120.0f, -1);
    mEnergyBar.Read(group);
    group.ReadBits(value, 2);
    mDirection = (eDirection)value;
    group.ReadBits(value, 2);
    if (UnitControllerPtr(mCtrl))
    {
        UnitControllerPtr(mCtrl)->mLowLevel.mFoldStatus = (FoldStatus)value;
    }
    group.ReadBits(value, 4);
    if ((int)value != mState)
    {
        if (value == Rolling)
        {
            SetCollisionModel(&mClass->mCollisionBall);
        }
        else if (mState == Rolling)
        {
            SetCollisionModel(&mClass->mCollisionModel);
        }
        mState = value;
        if (value == Dead)
        {
            float fTime;
            group.ReadFixed(fTime, 0.0f, 10.0f, 24);
            ZephyrAnim* pAnim = mClass->mAnimations[Dying];
            mTime = mClass->mTimeTotals[Dying];
            mZephyrPoseDyn.SetLoop(0);
            mZephyrPoseDyn.PlayAnimForward();
            mZephyrPoseDyn.SetAnimation(pAnim, 30.0f);
            mZephyrPoseDyn.SetCurTime(0.0f);
            mZephyrPoseDyn.Update(mTime);
        }
        else
        {
            ZephyrAnim* pAnim = mClass->mAnimations[value];
            group.ReadFixed(mTime, 0.0f, 10.0f, 24);
            mZephyrPoseDyn.SetLoop(0);
            mZephyrPoseDyn.SetAnimation(pAnim, 30.0f);
            if (mDirection == Backward)
            {
                mZephyrPoseDyn.PlayAnimBackward();
                mZephyrPoseDyn.SetCurTime(1.0f);
                mZephyrPoseDyn.Update(mClass->mTimeTotals[mState] - mTime);
            }
            else
            {
                mZephyrPoseDyn.PlayAnimForward();
                mZephyrPoseDyn.SetCurTime(0.0f);
                mZephyrPoseDyn.Update(mTime);
            }
        }
    }
    else
    {
        ZephyrAnim* pAnim = mClass->mAnimations[mState == Dead ? Dying : mState];
        group.ReadFixed(mTime, 0.0f, 10.0f, 24);
        mZephyrPoseDyn.SetLoop(0);
        mZephyrPoseDyn.SetAnimation(pAnim, 30.0f);
        if (mDirection == Backward)
        {
            mZephyrPoseDyn.PlayAnimBackward();
            mZephyrPoseDyn.SetCurTime(1.0f);
            mZephyrPoseDyn.Update(mClass->mTimeTotals[mState] - mTime);
        }
        else
        {
            mZephyrPoseDyn.PlayAnimForward();
            mZephyrPoseDyn.SetCurTime(0.0f);
            mZephyrPoseDyn.Update(mTime);
        }
    }
    ReadCosSin(group, mTurnOffset);
    ReadCosSin(group, mPitchOffset);
    BuildWorldMatrices();
    float fVal;
    ReadThrust(group, fVal);
    SetThrust(fVal);
    ReadThrust(group, fVal);
    SetStrafe(fVal);
    ReadThrust(group, fVal);
    SetTurn(fVal);
    ReadThrust(group, fVal);
    SetPitch(fVal);
    group.ReadFixed(mCurHealth, 0.0f, mMaxHealth, 11);
    group.ReadBits(value, 1);
    mIsAlive = value;
    if (mMaxShield > 0.0f)
    {
        group.ReadFixed(mCurShield, 0.0f, mMaxShield, 11);
        group.ReadBits(value, 1);
        mIsShielded = value;
    }
    group.ReadBits(*(unsigned int*)&mPitchValue, 32);
    group.ReadBits(*(unsigned int*)&mBallAngularVelocity, 32);
    ReadCosSin(group, mBallOrientation);
    ReadCosSin(group, mBallLean);
    ReadPilots(group, this);
    bool hasOffense;
    group.Read(hasOffense);
    if (hasOffense)
    {
        group.ReadFixed(mBuffOffenseTimer, 0.0f, 350.0f, 16);
        group.ReadFixed(mBuffOffenseMult, 0.0f, 1.0f, 16);
    }
    else
    {
        mBuffOffenseTimer = 0.0f;
    }
    bool hasDefense;
    group.Read(hasDefense);
    if (hasDefense)
    {
        group.ReadFixed(mBuffDefenseTimer, 0.0f, 350.0f, 16);
        group.ReadFixed(mBuffDefenseMult, 0.0f, 1.0f, 16);
    }
    else
    {
        mBuffDefenseTimer = 0.0f;
    }
    bool hasHealthBuff;
    group.Read(hasHealthBuff);
    if (hasHealthBuff)
    {
        group.ReadFixed(mBuffHealthTimer, 0.0f, 350.0f, 16);
        group.ReadFixed(mBuffHealthRate, 0.0f, 1000.0f, 16);
    }
    else
    {
        mBuffHealthTimer = 0.0f;
    }
    bool hasDamageDebuff;
    group.Read(hasDamageDebuff);
    if (hasDamageDebuff)
    {
        group.ReadFixed(mDebuffDamageTimer, 0.0f, 350.0f, 16);
        group.ReadFixed(mDebuffDamageRate, 0.0f, 1000.0f, 16);
        ReadDamageOwner(group, mDebuffDamageOwner);
    }
    else
    {
        mDebuffDamageTimer = 0.0f;
    }
    if (mPlayerId >= 0)
    {
        bool collidedWithNonTerrain;
        group.Read(collidedWithNonTerrain);
        mLastCollidedWithNonTerrain = collidedWithNonTerrain;
        ReadPositionVector(group, mLastPosition);
        ReadUnitVector(group, mGroundNormal);
        float turn;
        ReadThrust(group, turn);
        if (mCtrl)
        {
            ((PlayerController*)mCtrl)->mMouseTurnBuildup = turn;
        }
        ReadThrust(group, mTurnBuildup);
        group.Read(mTargetInfo.mIsAiming);
        group.ReadFixed(mTurnAdjusted, -1.0f, 2.0f, 16);
        group.ReadFixed(mPitchAdjusted, -1.0f, 2.0f, 16);
        group.ReadFixed(mTurnAuto, -1.0f, 1.0f, 16);
        group.ReadFixed(mPitchAuto, -1.0f, 1.0f, 16);
        group.Read(mUsingTurnAdjusted);
        bool hasTarget;
        group.Read(hasTarget);
        SetTargetLockedObj(hasTarget ? ReadObjectPtr(group) : 0);
        if (NetGame::IsFullState() || NetGame::GetJoystickIndex(mPlayerId) >= 0)
        {
            ReadTrigger(group, &mControlSprint);
            ReadTrigger(group, &mControlThrustFwd);
            bool falling;
            group.Read(falling);
            if (falling)
            {
                mFallTimer = 0.1f;
            }
            else
            {
                mFallTimer = 0.0f;
            }
            ReadTrigger(group, &mControlJump);
            ReadTrigger(group, &mControlZoom);
            for (int i = 0; i < 2; ++i)
            {
                if (mWeaponIndex[i] < 0)
                {
                    continue;
                }
                ReadTrigger(group, &mControlFire[i]);
                ReadWeapon(group, mWeapon[mWeaponIndex[i]]);
            }
            if (mCharacter)
            {
                mCharacter->Read(group);
            }
        }
    }
    PropagateTeam(mCharacter, mTeam);
    SetNetLOD(0);
}

void EntityDroideka::WriteLateState(NetPktGroup& group)
{
    const PblMatrix& matrix = GetMatrix();
    group.Write(mCtrl != 0);
    WriteMatrix(group, matrix);
    WriteVelocity(group, mVelocity, 5120.0f, -1);
    group.WriteBits(mDirection, 2);
    if (UnitControllerPtr(mCtrl))
    {
        group.WriteBits(UnitControllerPtr(mCtrl)->mLowLevel.mFoldStatus, 2);
    }
    else
    {
        group.WriteBits(0, 2);
    }
    group.WriteBits(mState, 4);
    group.WriteFixed(mTime, 0.0f, 10.0f, 24);
    WriteCosSin(group, mTurnOffset);
    WriteCosSin(group, mPitchOffset);
    WriteThrust(group, mControlMove);
    WriteThrust(group, mControlStrafe);
    WriteThrust(group, mControlTurn);
    WriteThrust(group, mControlPitch);
    group.WriteBits(*(const unsigned int*)&mPitchValue, 32);
    group.WriteBits(*(const unsigned int*)&mBallAngularVelocity, 32);
    WriteCosSin(group, mBallOrientation);
    WriteCosSin(group, mBallLean);
    const bool bOffense = mBuffOffenseTimer > 0.0f;
    group.Write(bOffense);
    if (bOffense)
    {
        group.WriteFixed(mBuffOffenseTimer, 0.0f, 350.0f, 16);
        group.WriteFixed(mBuffOffenseMult, 0.0f, 1.0f, 16);
    }
    const bool bDefense = mBuffDefenseTimer > 0.0f;
    group.Write(bDefense);
    if (bDefense)
    {
        group.WriteFixed(mBuffDefenseTimer, 0.0f, 350.0f, 16);
        group.WriteFixed(mBuffDefenseMult, 0.0f, 1.0f, 16);
    }
    const bool bHealth = mBuffHealthTimer > 0.0f;
    group.Write(bHealth);
    if (bHealth)
    {
        group.WriteFixed(mBuffHealthTimer, 0.0f, 350.0f, 16);
        group.WriteFixed(mBuffHealthRate, 0.0f, 1000.0f, 16);
    }
    const bool bDebuff = mDebuffDamageTimer > 0.0f;
    group.Write(bDebuff);
    if (bDebuff)
    {
        group.WriteFixed(mDebuffDamageTimer, 0.0f, 350.0f, 16);
        group.WriteFixed(mDebuffDamageRate, 0.0f, 1000.0f, 16);
    }
    group.Write(mLastCollidedWithNonTerrain);
    WritePositionVector(group, mLastPosition);
    WriteUnitVector(group, mGroundNormal);
    WriteThrust(group, mCtrl ? ((PlayerController*)mCtrl)->GetMouseBuildup() : 0.0f);
    WriteThrust(group, mTurnBuildup);
    group.Write(mTargetInfo.mIsAiming);
    group.WriteFixed(mTurnAdjusted, -1.0f, 2.0f, 16);
    group.WriteFixed(mPitchAdjusted, -1.0f, 2.0f, 16);
    group.WriteFixed(mTurnAuto, -1.0f, 1.0f, 16);
    group.WriteFixed(mPitchAuto, -1.0f, 1.0f, 16);
    group.Write(mUsingTurnAdjusted);
}

void EntityDroideka::ReadLateState(NetPktGroup& group)
{
    unsigned int value;
    bool hasController;
    group.Read(hasController);
    PblMatrix matrix;
    ReadMatrix(group, matrix);
    Move(matrix);
    const PblVector3& position = GetPosition();
    memcpy(&mLastPosition, &position, sizeof(position));
    ReadVelocity(group, mVelocity, 5120.0f, -1);
    group.ReadBits(value, 2);
    mDirection = (eDirection)value;
    group.ReadBits(value, 2);
    if (UnitControllerPtr(mCtrl))
    {
        UnitControllerPtr(mCtrl)->mLowLevel.mFoldStatus = (FoldStatus)value;
    }
    group.ReadBits(value, 4);
    if ((int)value != mState)
    {
        mState = value;
        if (value == Dead)
        {
            float fTime;
            group.ReadFixed(fTime, 0.0f, 10.0f, 24);
            ZephyrAnim* pAnim = mClass->mAnimations[Dying];
            mTime = mClass->mTimeTotals[Dying];
            mZephyrPoseDyn.SetLoop(0);
            mZephyrPoseDyn.PlayAnimForward();
            mZephyrPoseDyn.SetAnimation(pAnim, 30.0f);
            mZephyrPoseDyn.SetCurTime(0.0f);
            mZephyrPoseDyn.Update(mTime);
        }
        else
        {
            ZephyrAnim* pAnim = mClass->mAnimations[value];
            group.ReadFixed(mTime, 0.0f, 10.0f, 24);
            mZephyrPoseDyn.SetLoop(0);
            mZephyrPoseDyn.SetAnimation(pAnim, 30.0f);
            if (mDirection == Backward)
            {
                mZephyrPoseDyn.PlayAnimBackward();
                mZephyrPoseDyn.SetCurTime(1.0f);
                mZephyrPoseDyn.Update(mClass->mTimeTotals[mState] - mTime);
            }
            else
            {
                mZephyrPoseDyn.PlayAnimForward();
                mZephyrPoseDyn.SetCurTime(0.0f);
                mZephyrPoseDyn.Update(mTime);
            }
        }
    }
    else
    {
        ZephyrAnim* pAnim = mClass->mAnimations[mState == Dead ? Dying : mState];
        group.ReadFixed(mTime, 0.0f, 10.0f, 24);
        mZephyrPoseDyn.SetLoop(0);
        mZephyrPoseDyn.SetAnimation(pAnim, 30.0f);
        if (mDirection == Backward)
        {
            mZephyrPoseDyn.PlayAnimBackward();
            mZephyrPoseDyn.SetCurTime(1.0f);
            mZephyrPoseDyn.Update(mClass->mTimeTotals[mState] - mTime);
        }
        else
        {
            mZephyrPoseDyn.PlayAnimForward();
            mZephyrPoseDyn.SetCurTime(0.0f);
            mZephyrPoseDyn.Update(mTime);
        }
    }
    ReadCosSin(group, mTurnOffset);
    ReadCosSin(group, mPitchOffset);
    BuildWorldMatrices();
    float fVal;
    ReadThrust(group, fVal);
    SetThrust(fVal);
    ReadThrust(group, fVal);
    SetStrafe(fVal);
    ReadThrust(group, fVal);
    SetTurn(fVal);
    ReadThrust(group, fVal);
    SetPitch(fVal);
    group.ReadBits(*(unsigned int*)&mPitchValue, 32);
    group.ReadBits(*(unsigned int*)&mBallAngularVelocity, 32);
    ReadCosSin(group, mBallOrientation);
    ReadCosSin(group, mBallLean);
    bool hasOffense;
    group.Read(hasOffense);
    if (hasOffense)
    {
        group.ReadFixed(mBuffOffenseTimer, 0.0f, 350.0f, 16);
        group.ReadFixed(mBuffOffenseMult, 0.0f, 1.0f, 16);
    }
    else
    {
        mBuffOffenseTimer = 0.0f;
    }
    bool hasDefense;
    group.Read(hasDefense);
    if (hasDefense)
    {
        group.ReadFixed(mBuffDefenseTimer, 0.0f, 350.0f, 16);
        group.ReadFixed(mBuffDefenseMult, 0.0f, 1.0f, 16);
    }
    else
    {
        mBuffDefenseTimer = 0.0f;
    }
    bool hasHealthBuff;
    group.Read(hasHealthBuff);
    if (hasHealthBuff)
    {
        group.ReadFixed(mBuffHealthTimer, 0.0f, 350.0f, 16);
        group.ReadFixed(mBuffHealthRate, 0.0f, 1000.0f, 16);
    }
    else
    {
        mBuffHealthTimer = 0.0f;
    }
    bool hasDamageDebuff;
    group.Read(hasDamageDebuff);
    if (hasDamageDebuff)
    {
        group.ReadFixed(mDebuffDamageTimer, 0.0f, 350.0f, 16);
        group.ReadFixed(mDebuffDamageRate, 0.0f, 1000.0f, 16);
    }
    else
    {
        mDebuffDamageTimer = 0.0f;
    }
    bool collidedWithNonTerrain;
    group.Read(collidedWithNonTerrain);
    mLastCollidedWithNonTerrain = collidedWithNonTerrain;
    ReadPositionVector(group, mLastPosition);
    ReadUnitVector(group, mGroundNormal);
    float turn;
    ReadThrust(group, turn);
    if (mCtrl)
    {
        ((PlayerController*)mCtrl)->mMouseTurnBuildup = turn;
    }
    ReadThrust(group, mTurnBuildup);
    group.Read(mTargetInfo.mIsAiming);
    group.ReadFixed(mTurnAdjusted, -1.0f, 2.0f, 16);
    group.ReadFixed(mPitchAdjusted, -1.0f, 2.0f, 16);
    group.ReadFixed(mTurnAuto, -1.0f, 1.0f, 16);
    group.ReadFixed(mPitchAuto, -1.0f, 1.0f, 16);
    group.Read(mUsingTurnAdjusted);
}

extern PblVector3 gCameraFrontPos;

namespace GameVoiceChat
{
void PlayerChange();
}

void WriteDamageOwner(NetPktGroup& group, const DamageOwner& owner);

int gSoldierLodCount;

void EntityDroideka::WriteObject(NetPktGroup& group, NetObjState*)
{
    const int clientId = NetGame::GetCurDst();
    if (clientId == 1)
    {
        ++gDebugCount;
    }
    const PblMatrix& matrix = GetMatrix();
    if (!NetGame::IsFullState())
    {
        SetNetLOD(ComputeNetLOD(matrix.GetTranslation(), mPlayerId));
        WriteNetLOD(group);
    }
    group.Write(mCtrl != 0);
    WriteMatrix(group, matrix);
    WriteVelocity(group, mVelocity, 5120.0f, -1);
    mEnergyBar.Write(group);
    group.WriteBits(mDirection, 2);
    if (UnitControllerPtr(mCtrl))
    {
        group.WriteBits(UnitControllerPtr(mCtrl)->mLowLevel.mFoldStatus, 2);
    }
    else
    {
        group.WriteBits(0, 2);
    }
    group.WriteBits(mState, 4);
    group.WriteFixed(mTime, 0.0f, 10.0f, 24);
    WriteCosSin(group, mTurnOffset);
    WriteCosSin(group, mPitchOffset);
    WriteThrust(group, mControlMove);
    WriteThrust(group, mControlStrafe);
    WriteThrust(group, mControlTurn);
    WriteThrust(group, mControlPitch);
    group.WriteFixed(mCurHealth, 0.0f, mMaxHealth, 11);
    group.WriteBits(mIsAlive, 1);
    if (mMaxShield > 0.0f)
    {
        group.WriteFixed(mCurShield, 0.0f, mMaxShield, 11);
        group.WriteBits(mIsShielded, 1);
    }
    group.WriteBits(*(const unsigned int*)&mPitchValue, 32);
    group.WriteBits(*(const unsigned int*)&mBallAngularVelocity, 32);
    WriteCosSin(group, mBallOrientation);
    WriteCosSin(group, mBallLean);
    WritePilots(group, this);
    const bool bOffense = mBuffOffenseTimer > 0.0f;
    group.Write(bOffense);
    if (bOffense)
    {
        group.WriteFixed(mBuffOffenseTimer, 0.0f, 350.0f, 16);
        group.WriteFixed(mBuffOffenseMult, 0.0f, 1.0f, 16);
    }
    const bool bDefense = mBuffDefenseTimer > 0.0f;
    group.Write(bDefense);
    if (bDefense)
    {
        group.WriteFixed(mBuffDefenseTimer, 0.0f, 350.0f, 16);
        group.WriteFixed(mBuffDefenseMult, 0.0f, 1.0f, 16);
    }
    const bool bHealth = mBuffHealthTimer > 0.0f;
    group.Write(bHealth);
    if (bHealth)
    {
        group.WriteFixed(mBuffHealthTimer, 0.0f, 350.0f, 16);
        group.WriteFixed(mBuffHealthRate, 0.0f, 1000.0f, 16);
    }
    const bool bDebuff = mDebuffDamageTimer > 0.0f;
    group.Write(bDebuff);
    if (bDebuff)
    {
        group.WriteFixed(mDebuffDamageTimer, 0.0f, 350.0f, 16);
        group.WriteFixed(mDebuffDamageRate, 0.0f, 1000.0f, 16);
        WriteDamageOwner(group, mDebuffDamageOwner);
    }
    if (mPlayerId >= 0)
    {
        group.Write(mLastCollidedWithNonTerrain);
        WritePositionVector(group, mLastPosition);
        WriteUnitVector(group, mGroundNormal);
        WriteThrust(group, mCtrl ? ((PlayerController*)mCtrl)->GetMouseBuildup() : 0.0f);
        WriteThrust(group, mTurnBuildup);
        group.Write(mTargetInfo.mIsAiming);
        group.WriteFixed(mTurnAdjusted, -1.0f, 2.0f, 16);
        group.WriteFixed(mPitchAdjusted, -1.0f, 2.0f, 16);
        group.WriteFixed(mTurnAuto, -1.0f, 1.0f, 16);
        group.WriteFixed(mPitchAuto, -1.0f, 1.0f, 16);
        group.Write(mUsingTurnAdjusted);
        if (mTargetLockedObj && GetUniqObjectId(mTargetLockedObj) != 63)
        {
            group.WriteBits(1, 1);
            WriteObjectPtr(group, mTargetLockedObj);
        }
        else
        {
            group.WriteBits(0, 1);
        }
        if (NetGame::IsFullState() || NetGame::IsLocalTo(clientId, mPlayerId))
        {
            WriteTrigger(group, const_cast<Trigger*>(&mControlSprint));
            WriteTrigger(group, const_cast<Trigger*>(&mControlThrustFwd));
            group.Write(mFallTimer >= 0.1f);
            WriteTrigger(group, const_cast<Trigger*>(&mControlJump));
            WriteTrigger(group, const_cast<Trigger*>(&mControlZoom));
            for (int i = 0; i < 2; ++i)
            {
                if (mWeaponIndex[i] < 0)
                {
                    continue;
                }
                WriteTrigger(group, const_cast<Trigger*>(&mControlFire[i]));
                WriteWeapon(group, mWeapon[mWeaponIndex[i]]);
            }
            if (mCharacter)
            {
                mCharacter->Write(group);
            }
        }
    }
    SetNetLOD(0);
}

void EntitySoldier::WriteObject(NetPktGroup& group, NetObjState*)
{
    const int clientId = NetGame::GetCurDst();
    const PblMatrix& matrix = GetMatrix();
    if (!NetGame::IsFullState())
    {
        const PblVector3& position = matrix.GetTranslation();
        int precision = ComputeNetLOD(position, mPlayerId);
        if (!precision && gSoldierLodCount < 3)
        {
            if (SquaredLengthXZ(gCameraFrontPos - position) < 625.0f)
            {
                precision = 1;
                ++gSoldierLodCount;
            }
        }
        SetNetLOD(precision);
        WriteNetLOD(group);
    }
    const bool bHasController = mCtrl != 0;
    group.Write(bHasController);
    const bool bActive = static_cast<Controllable*>(this)->IsThreadActive();
    group.Write(bActive);
    if (bActive)
    {
        bool bFullMatrix = true;
        PblQuaternion q(matrix);
        if ((float)fabs((double)q._fX) < 0.0001f && (float)fabs((double)q._fZ) < 0.0001f)
        {
            bFullMatrix = false;
        }
        group.Write(bFullMatrix);
        if (bFullMatrix)
        {
            WriteMatrix(group, matrix);
        }
        else
        {
            WriteFixed(quatConvert, group, q._fY);
            WriteFixed(quatConvert, group, q._fS);
            WritePositionVector(group, matrix.GetTranslation());
        }
        WriteVelocity(group, mVelocity,
                   mClass->mJumpVerticalSpeed * 2.0f + mClass->mMaxSpeed + mClass->mJetJump, -1);
        mEnergyBar.Write(group);
        group.WriteBits(mActiveIndex + 1, 4);
        group.WriteBits(mActiveChannel + 1, 2);
    }
    group.WriteBits(mState, 4);
    group.Write((mFlags & flags_isGrounded) != 0);
    group.Write((mFlags & flags_fallTimer) != 0);
    group.WriteFixed(mStateTimer, 0.0f, 8.0f, 13);
    group.WriteBits(mStanceIndex, 4);
    group.Write(_bActive);
    unsigned int collision = 0;
    if (IsInCollisionList())
    {
        collision = GetCollisionType() == COLL_SOFT ? 1 : 2;
    }
    group.WriteBits(collision, 2);
    group.Write(mTargetInfo.mIsAiming);
    group.WriteBits(GetTeam(), 2);
    group.WriteBits(GetPerceivedTeam(), 2);
    WriteCharacter(group, mCharacter);
    WriteThrust(group, mControlMove);
    WriteThrust(group, mControlStrafe);
    WriteThrust(group, mControlTurn);
    WriteThrust(group, mControlPitch);
    WriteCharacter(group, mDamageOwner.mCharacter);
    group.WriteFixed(mCurHealth, 0.0f, mMaxHealth, 11);
    group.WriteBits(mIsAlive, 1);
    if (mMaxShield > 0.0f)
    {
        group.WriteFixed(mCurShield, 0.0f, mMaxShield, 11);
        group.WriteBits(mIsShielded, 1);
    }
    group.WriteBits(*(const unsigned int*)&mInputLockTime, 32);
    WriteSwitch(group, mControlSwitch[0]);
    WriteTrigger(group, const_cast<Trigger*>(&mControlView));
    WriteTrigger(group, const_cast<Trigger*>(&mControlCrouch));
    WriteTrigger(group, const_cast<Trigger*>(&mControlSpecialMove));
    for (int i = 0; i < 2; ++i)
    {
        if (mWeaponIndex[i] >= 0)
        {
            group.WriteBits(mWeaponIndex[i], 3);
        }
    }
    for (int i = 0; i < 2; ++i)
    {
        if (mWeaponIndex[i] < 0)
        {
            continue;
        }
        if (mWeapon[mWeaponIndex[i]]->IsRtti(WeaponInvisibility::rttiHashWeaponInvisibility) ||
            mWeapon[mWeaponIndex[i]]->IsRtti(WeaponDisguise::rttiHashWeaponDisguise))
        {
            mWeapon[mWeaponIndex[i]]->Write(group);
        }
    }
    group.WriteBits(m_uiInvisibilityAlpha, 8);
    if (mClass->mJetFuelRechargeRate > 0.0f)
    {
        WriteJetFuel(group, mJetFuel);
    }
    const bool bOffense = mBuffOffenseTimer > 0.0f;
    group.Write(bOffense);
    if (bOffense)
    {
        group.WriteFixed(mBuffOffenseTimer, 0.0f, 350.0f, 16);
        group.WriteFixed(mBuffOffenseMult, 0.0f, 1.0f, 16);
    }
    const bool bDefense = mBuffDefenseTimer > 0.0f;
    group.Write(bDefense);
    if (bDefense)
    {
        group.WriteFixed(mBuffDefenseTimer, 0.0f, 350.0f, 16);
        group.WriteFixed(mBuffDefenseMult, 0.0f, 1.0f, 16);
    }
    const bool bHealth = mBuffHealthTimer > 0.0f;
    group.Write(bHealth);
    if (bHealth)
    {
        group.WriteFixed(mBuffHealthTimer, 0.0f, 350.0f, 16);
        group.WriteFixed(mBuffHealthRate, 0.0f, 1000.0f, 16);
    }
    const bool bDebuff = mDebuffDamageTimer > 0.0f;
    group.Write(bDebuff);
    if (bDebuff)
    {
        group.WriteFixed(mDebuffDamageTimer, 0.0f, 350.0f, 16);
        group.WriteFixed(mDebuffDamageRate, 0.0f, 1000.0f, 16);
        WriteDamageOwner(group, mDebuffDamageOwner);
    }
    const bool bSmolder = mSmolderTimer > 0.0f;
    group.Write(bSmolder);
    if (bSmolder)
    {
        group.WriteFixed(mSmolderTimer, 0.0f, 350.0f, 16);
        group.WriteFixed(mSmolderDamageRate, 0.0f, 1000.0f, 16);
        WriteDamageOwner(group, mSmolderDamageOwner);
    }
    if (mPlayerId >= 0)
    {
        if (static_cast<Controllable*>(this)->IsThreadActive())
        {
            group.Write(mLastCollidedWithNonTerrain);
            WritePositionVector(group, mLastPosition);
            WriteUnitVector(group, mGroundNormal);
        }
        WriteThrust(group, mTurnBuildup);
        group.WriteFixed(mTurnAdjusted, -1.0f, 2.0f, 16);
        group.WriteFixed(mPitchAdjusted, -1.0f, 2.0f, 16);
        group.WriteFixed(mTurnAuto, -1.0f, 1.0f, 16);
        group.WriteFixed(mPitchAuto, -1.0f, 1.0f, 16);
        group.Write(mUsingTurnAdjusted);
        if (mTargetLockedObj && (IsNeverDies(mTargetLockedObj->GetEntityType()) ||
                                 GetUniqObjectId(mTargetLockedObj) != 63))
        {
            group.WriteBits(1, 1);
            WriteObjectPtr(group, mTargetLockedObj);
        }
        else
        {
            group.WriteBits(0, 1);
        }
        if (NetGame::IsLocalTo(clientId, mPlayerId) || NetGame::IsFullState())
        {
            group.Write(mCanChangeClass != 0);
            WriteTrigger(group, const_cast<Trigger*>(&mControlZoom));
            WriteTrigger(group, const_cast<Trigger*>(&mControlJump));
            WriteTrigger(group, const_cast<Trigger*>(&mControlSprint));
            WriteTrigger(group, const_cast<Trigger*>(&mControlThrustFwd));
            if (mCharacter)
            {
                mCharacter->Write(group);
            }
        }
        for (int i = 0; i < 2; ++i)
        {
            if (mWeaponIndex[i] >= 0)
            {
                WriteTrigger(group, const_cast<Trigger*>(&mControlFire[i]));
            }
        }
        group.Write(mMarkedForDeath != 0);
        if (bHasController)
        {
            WriteThrust(group, ((PlayerController*)mCtrl)->GetMouseBuildup());
        }
    }
    if (netLOD == 1)
    {
        WriteAngle(group, mPitchValue);
        for (int i = 0; i < 2; ++i)
        {
            if (mWeaponIndex[i] >= 0)
            {
                WriteWeapon(group, mWeapon[mWeaponIndex[i]]);
            }
        }
    }
    MedalsMgr* pMedals = mCharacter ? mCharacter->mMedalsMgr : 0;
    if (pMedals)
    {
        group.WriteBits(1, 1);
        pMedals->WriteObject(group);
    }
    else
    {
        group.WriteBits(0, 1);
    }
    SetNetLOD(0);
}

void EntitySoldier::WriteLateState(NetPktGroup& group)
{
    const PblMatrix& matrix = GetMatrix();
    const bool bHasController = mCtrl != 0;
    group.Write(bHasController);
    const bool bActive = static_cast<Controllable*>(this)->IsThreadActive();
    group.Write(bActive);
    if (bActive)
    {
        bool bFullMatrix = true;
        PblQuaternion q(matrix);
        if ((float)fabs((double)q._fX) < 0.0001f && (float)fabs((double)q._fZ) < 0.0001f)
        {
            bFullMatrix = false;
        }
        group.Write(bFullMatrix);
        if (bFullMatrix)
        {
            WriteMatrix(group, matrix);
        }
        else
        {
            WriteFixed(quatConvert, group, q._fY);
            WriteFixed(quatConvert, group, q._fS);
            WritePositionVector(group, matrix.GetTranslation());
        }
        WriteVelocity(group, mVelocity,
                   mClass->mJumpVerticalSpeed * 2.0f + mClass->mMaxSpeed + mClass->mJetJump, -1);
    }
    group.WriteBits(mState, 4);
    group.Write((mFlags & flags_isGrounded) != 0);
    group.Write((mFlags & flags_fallTimer) != 0);
    group.WriteFixed(mStateTimer, 0.0f, 8.0f, 13);
    group.WriteBits(mStanceIndex, 4);
    group.Write(mTargetInfo.mIsAiming);
    WriteThrust(group, mControlMove);
    WriteThrust(group, mControlStrafe);
    WriteThrust(group, mControlTurn);
    WriteThrust(group, mControlPitch);
    WriteCharacter(group, mDamageOwner.mCharacter);
    group.WriteBits(*(const unsigned int*)&mInputLockTime, 32);
    WriteSwitch(group, mControlSwitch[0]);
    WriteTrigger(group, const_cast<Trigger*>(&mControlView));
    WriteTrigger(group, const_cast<Trigger*>(&mControlCrouch));
    WriteTrigger(group, const_cast<Trigger*>(&mControlSpecialMove));
    if (mClass->mJetFuelRechargeRate > 0.0f)
    {
        WriteJetFuel(group, mJetFuel);
    }
    const bool bOffense = mBuffOffenseTimer > 0.0f;
    group.Write(bOffense);
    if (bOffense)
    {
        group.WriteFixed(mBuffOffenseTimer, 0.0f, 350.0f, 16);
        group.WriteFixed(mBuffOffenseMult, 0.0f, 1.0f, 16);
    }
    const bool bDefense = mBuffDefenseTimer > 0.0f;
    group.Write(bDefense);
    if (bDefense)
    {
        group.WriteFixed(mBuffDefenseTimer, 0.0f, 350.0f, 16);
        group.WriteFixed(mBuffDefenseMult, 0.0f, 1.0f, 16);
    }
    const bool bHealth = mBuffHealthTimer > 0.0f;
    group.Write(bHealth);
    if (bHealth)
    {
        group.WriteFixed(mBuffHealthTimer, 0.0f, 350.0f, 16);
        group.WriteFixed(mBuffHealthRate, 0.0f, 1000.0f, 16);
    }
    const bool bDebuff = mDebuffDamageTimer > 0.0f;
    group.Write(bDebuff);
    if (bDebuff)
    {
        group.WriteFixed(mDebuffDamageTimer, 0.0f, 350.0f, 16);
        group.WriteFixed(mDebuffDamageRate, 0.0f, 1000.0f, 16);
    }
    const bool bSmolder = mSmolderTimer > 0.0f;
    group.Write(bSmolder);
    if (bSmolder)
    {
        group.WriteFixed(mSmolderTimer, 0.0f, 350.0f, 16);
        group.WriteFixed(mSmolderDamageRate, 0.0f, 1000.0f, 16);
    }
    if (static_cast<Controllable*>(this)->IsThreadActive())
    {
        group.Write(mLastCollidedWithNonTerrain);
        WritePositionVector(group, mLastPosition);
        WriteUnitVector(group, mGroundNormal);
    }
    WriteThrust(group, mTurnBuildup);
    group.WriteFixed(mTurnAdjusted, -1.0f, 2.0f, 16);
    group.WriteFixed(mPitchAdjusted, -1.0f, 2.0f, 16);
    group.WriteFixed(mTurnAuto, -1.0f, 1.0f, 16);
    group.WriteFixed(mPitchAuto, -1.0f, 1.0f, 16);
    group.Write(mUsingTurnAdjusted);
    WriteTrigger(group, const_cast<Trigger*>(&mControlZoom));
    WriteTrigger(group, const_cast<Trigger*>(&mControlJump));
    if (bHasController)
    {
        WriteThrust(group, ((PlayerController*)mCtrl)->GetMouseBuildup());
    }
    WriteAngle(group, mPitchValue);
}

void EntitySoldier::ReadObject(NetPktGroup& group, NetObjState*)
{
    if (!NetGame::IsFullState())
    {
        ReadNetLOD(group);
    }
    unsigned int value;
    bool bHasController;
    group.Read(bHasController);
    bool bActive;
    group.Read(bActive);
    if (bActive)
    {
        PblMatrix matrix;
        bool fullMatrix;
        group.Read(fullMatrix);
        if (fullMatrix)
        {
            ReadMatrix(group, matrix);
        }
        else
        {
            PblQuaternion q;
            float y;
            float s;
            ReadFixed(quatConvert, group, y);
            ReadFixed(quatConvert, group, s);
            PblVector3 position;
            ReadPositionVector(group, position);
            q.SetX(0.0f);
            q._fY = y;
            q._fZ = 0.0f;
            q._fS = s;
            matrix = PblMatrix(q, position);
        }
        PblVector3 velocity;
        ReadVelocity(group, velocity,
                   mClass->mJumpVerticalSpeed * 2.0f + mClass->mMaxSpeed + mClass->mJetJump, -1);
        Move(matrix, velocity);
        const PblVector3& position = static_cast<CollisionObject*>(this)->GetPosition();
        memcpy(&mLastPosition, &position, sizeof(position));
        mEnergyBar.Read(group);
        const int iOldIndex = mActiveIndex;
        const int iOldChannel = mActiveChannel;
        group.ReadBits(value, 4);
        mActiveIndex = (char)(value - 1);
        group.ReadBits(value, 2);
        mActiveChannel = (char)(value - 1);
        if (mActiveChannel != iOldChannel || mActiveIndex != iOldIndex)
        {
            if (iOldIndex >= 0)
            {
                mWeapon[iOldIndex]->Deselect(iOldChannel, false);
            }
            if (mActiveIndex >= 0)
            {
                PblVector3 localVelocity;
                localVelocity.x = DotProduct(mVelocity, mMatrix.GetXAxis());
                localVelocity.y = DotProduct(mVelocity, mMatrix.GetYAxis());
                localVelocity.z = DotProduct(mVelocity, mMatrix.GetZAxis());
                mWeapon[mActiveIndex]->Select(mActiveChannel, false);
                mWeapon[mActiveIndex]->NotifySoldierState(mState, mStateTimer, mInputLockTime > 0.0f,
                                                          mTargetInfo.mIsAiming, localVelocity);
            }
        }
    }
    group.ReadBits(value, 4);
    const SoldierState::SoldierState oldState = mState;
    mState = static_cast<SoldierState::SoldierState>(value);
    mNetJustChangedState = mState != oldState;
    if (value == SoldierState::CHOKE)
    {
        mAnimationHash = 0x144ebf32;
    }
    bool grounded;
    group.Read(grounded);
    bool bFallTimer;
    group.Read(bFallTimer);
    group.ReadFixed(mStateTimer, 0.0f, 8.0f, 13);
    group.ReadBits(value, 4);
    mStanceIndex = value;
    if (grounded)
    {
        mFlags |= flags_isGrounded;
    }
    else
    {
        mFlags &= ~flags_isGrounded;
    }
    if (bFallTimer)
    {
        mFlags |= flags_fallTimer;
    }
    else
    {
        mFlags &= ~flags_fallTimer;
    }
    const bool bThreadActive = static_cast<Controllable*>(this)->IsThreadActive();
    if (bActive)
    {
        if (!bThreadActive)
        {
            ActivatePhysics();
            TargetManager::AddTarget(this, true);
        }
    }
    else if (bThreadActive)
    {
        DeactivatePhysics();
        TargetManager::RemoveTarget(this);
    }
    if (!bHasController)
    {
        if (mCtrl)
        {
            ClearControllable();
            ReleaseController();
        }
    }
    else if (!mCtrl)
    {
        ClearControllable();
        SetupController();
        if (mCharacter && mCharacter->mRemote)
        {
            mCharacter->mRemote->SetPilot(0);
            mCharacter->mRemote->SetInitialPlayerId(-1);
            mCharacter->SetRemote(0);
        }
        if (mCharacter && mCharacter->mVehicle)
        {
            mCharacter->mVehicle->SetPilot(0);
            mCharacter->mVehicle->SetInitialPlayerId(-1);
            mCharacter->SetVehicle(0);
        }
    }
    RedSceneObject* pScene = static_cast<RedSceneObject*>(this);
    bool sceneActive;
    group.Read(sceneActive);
    if (sceneActive)
    {
        if (!_bActive)
        {
            pScene->Activate();
        }
    }
    else if (_bActive)
    {
        pScene->Deactivate();
    }
    group.ReadBits(value, 2);
    CollisionObject* pCollision = static_cast<CollisionObject*>(this);
    const bool bInList = pCollision->IsInCollisionList();
    if (value == 0)
    {
        if (bInList)
        {
            pCollision->RemoveFromCollisionManager();
        }
    }
    else if (value == 1)
    {
        if (!bInList || pCollision->GetCollisionType() != COLL_SOFT)
        {
            if (bInList)
            {
                pCollision->RemoveFromCollisionManager();
            }
            pCollision->AddSoftToCollisionManager();
        }
    }
    else if (!bInList || pCollision->GetCollisionType() != COLL_ATTACHED)
    {
        if (bInList)
        {
            pCollision->RemoveFromCollisionManager();
        }
        pCollision->AddAttachedToCollisionManager();
    }
    group.Read(mTargetInfo.mIsAiming);
    group.ReadBits(value, 2);
    SetTeam(value);
    group.ReadBits(value, 2);
    SetPerceivedTeam(value);
    Character* pNewCharacter = ReadCharacter(group);
    Character* pOldCharacter = mCharacter;
    Controllable* pSelf = static_cast<Controllable*>(this);
    bool bChanged = true;
    if (pNewCharacter)
    {
        if (pNewCharacter->mUnit != pSelf)
        {
            pNewCharacter->SetUnit(pSelf);
        }
    }
    else if (pOldCharacter)
    {
        const int iJoystick = NetGame::GetJoystickIndex(mInitialPlayerId);
        if (iJoystick >= 0 && Tracker::GetTracker(mInitialPlayerId)->IsFirstPersonView())
        {
            FirstPerson::Activate(iJoystick, false);
            FirstPerson::Update(iJoystick, TYPE_SOLDIER, -2, 0, 0);
        }
        Controllable* pRemote = pOldCharacter->mRemote;
        if (pRemote && pRemote->GetPilot() == pSelf)
        {
            pRemote->SetPilot(0);
            pOldCharacter->SetRemote(0);
        }
        Controllable* pVehicle = pOldCharacter->mVehicle;
        if (pVehicle && pVehicle->GetPilot() == pSelf)
        {
            pVehicle->SetPilot(0);
            pOldCharacter->SetVehicle(0);
        }
        pOldCharacter->SetUnit(0);
    }
    else
    {
        bChanged = false;
    }
    if (bChanged && pNewCharacter != pOldCharacter)
    {
        GameVoiceChat::PlayerChange();
        if (pOldCharacter)
        {
            Controllable* pRemote = pOldCharacter->mRemote;
            if (pRemote)
            {
                pOldCharacter->SetRemote(0);
                if (pNewCharacter)
                {
                    pNewCharacter->SetRemote(pRemote);
                }
                pRemote->ClearControllable();
                pRemote->ReleaseController();
                pRemote->SetCharacter(pNewCharacter);
            }
            Controllable* pVehicle = pOldCharacter->mVehicle;
            if (pVehicle)
            {
                pOldCharacter->SetVehicle(0);
                if (pNewCharacter)
                {
                    pNewCharacter->SetVehicle(pVehicle);
                }
                pVehicle->ClearControllable();
                pVehicle->ReleaseController();
                pVehicle->SetCharacter(pNewCharacter);
                TurnOffJetEffect();
            }
        }
        if (bHasController)
        {
            ClearControllable();
            ReleaseController();
        }
        SetCharacter(pNewCharacter);
        if (bHasController)
        {
            SetupController();
        }
    }
    float fSwitch;
    ReadThrust(group, fSwitch);
    SetThrust(fSwitch);
    ReadThrust(group, fSwitch);
    SetStrafe(fSwitch);
    ReadThrust(group, fSwitch);
    SetTurn(fSwitch);
    ReadThrust(group, fSwitch);
    SetPitch(fSwitch);
    mDamageOwner.mCharacter = ReadCharacter(group);
    group.ReadFixed(mCurHealth, 0.0f, mMaxHealth, 11);
    group.ReadBits(value, 1);
    mIsAlive = value;
    if (mMaxShield > 0.0f)
    {
        group.ReadFixed(mCurShield, 0.0f, mMaxShield, 11);
        group.ReadBits(value, 1);
        mIsShielded = value;
    }
    group.ReadBits(*(unsigned int*)&mInputLockTime, 32);
    ReadSwitch(group, fSwitch);
    SetSwitch(fSwitch, 0);
    ReadTrigger(group, &mControlView);
    ReadTrigger(group, &mControlCrouch);
    ReadTrigger(group, &mControlSpecialMove);
    for (int i = 0; i < 2; ++i)
    {
        if (mWeaponIndex[i] < 0)
        {
            continue;
        }
        group.ReadBits(value, 3);
        if (mWeaponIndex[i] != (char)value)
        {
            mWeapon[mWeaponIndex[i]]->Deselect(i, false);
            mWeaponIndex[i] = (char)value;
            mWeapon[mWeaponIndex[i]]->Select(i, false);
        }
    }
    for (int i = 0; i < 2; ++i)
    {
        if (mWeaponIndex[i] < 0)
        {
            continue;
        }
        if (mWeapon[mWeaponIndex[i]]->IsRtti(WeaponInvisibility::rttiHashWeaponInvisibility) ||
            mWeapon[mWeaponIndex[i]]->IsRtti(WeaponDisguise::rttiHashWeaponDisguise))
        {
            mWeapon[mWeaponIndex[i]]->Read(group);
        }
    }
    const unsigned char uiOldAlpha = m_uiInvisibilityAlpha;
    group.ReadBits(value, 8);
    m_uiInvisibilityAlpha = (unsigned char)value;
    UpdateInvisibility(uiOldAlpha);
    if (mClass->mJetFuelRechargeRate > 0.0f)
    {
        ReadJetFuel(group, mJetFuel);
    }
    bool hasOffense;
    group.Read(hasOffense);
    if (hasOffense)
    {
        group.ReadFixed(mBuffOffenseTimer, 0.0f, 350.0f, 16);
        group.ReadFixed(mBuffOffenseMult, 0.0f, 1.0f, 16);
    }
    else
    {
        mBuffOffenseTimer = 0.0f;
    }
    bool hasDefense;
    group.Read(hasDefense);
    if (hasDefense)
    {
        group.ReadFixed(mBuffDefenseTimer, 0.0f, 350.0f, 16);
        group.ReadFixed(mBuffDefenseMult, 0.0f, 1.0f, 16);
    }
    else
    {
        mBuffDefenseTimer = 0.0f;
    }
    bool hasHealthBuff;
    group.Read(hasHealthBuff);
    if (hasHealthBuff)
    {
        group.ReadFixed(mBuffHealthTimer, 0.0f, 350.0f, 16);
        group.ReadFixed(mBuffHealthRate, 0.0f, 1000.0f, 16);
    }
    else
    {
        mBuffHealthTimer = 0.0f;
    }
    bool hasDamageDebuff;
    group.Read(hasDamageDebuff);
    if (hasDamageDebuff)
    {
        group.ReadFixed(mDebuffDamageTimer, 0.0f, 350.0f, 16);
        group.ReadFixed(mDebuffDamageRate, 0.0f, 1000.0f, 16);
        ReadDamageOwner(group, mDebuffDamageOwner);
    }
    else
    {
        mDebuffDamageTimer = 0.0f;
    }
    bool hasSmolder;
    group.Read(hasSmolder);
    if (hasSmolder)
    {
        group.ReadFixed(mSmolderTimer, 0.0f, 350.0f, 16);
        group.ReadFixed(mSmolderDamageRate, 0.0f, 1000.0f, 16);
        ReadDamageOwner(group, mSmolderDamageOwner);
    }
    else
    {
        mSmolderTimer = 0.0f;
    }
    if (IsPlayer())
    {
        if (static_cast<Controllable*>(this)->IsThreadActive())
        {
            bool collidedWithNonTerrain;
            group.Read(collidedWithNonTerrain);
            mLastCollidedWithNonTerrain = collidedWithNonTerrain;
            ReadPositionVector(group, mLastPosition);
            ReadUnitVector(group, mGroundNormal);
        }
        ReadThrust(group, mTurnBuildup);
        group.ReadFixed(mTurnAdjusted, -1.0f, 2.0f, 16);
        group.ReadFixed(mPitchAdjusted, -1.0f, 2.0f, 16);
        group.ReadFixed(mTurnAuto, -1.0f, 1.0f, 16);
        group.ReadFixed(mPitchAuto, -1.0f, 1.0f, 16);
        group.Read(mUsingTurnAdjusted);
        bool hasTarget;
        group.Read(hasTarget);
        SetTargetLockedObj(hasTarget ? ReadObjectPtr(group) : 0);
        if (NetGame::GetJoystickIndex(mPlayerId) >= 0 || NetGame::IsFullState())
        {
            bool canChangeClass;
            group.Read(canChangeClass);
            mCanChangeClass = canChangeClass;
            ReadTrigger(group, &mControlZoom);
            ReadTrigger(group, &mControlJump);
            ReadTrigger(group, &mControlSprint);
            ReadTrigger(group, &mControlThrustFwd);
            if (mCharacter)
            {
                mCharacter->Read(group);
            }
        }
        for (int i = 0; i < 2; ++i)
        {
            if (mWeaponIndex[i] >= 0)
            {
                ReadTrigger(group, &mControlFire[i]);
            }
        }
        bool markedForDeath;
        group.Read(markedForDeath);
        mMarkedForDeath = markedForDeath;
        if (mMarkedForDeath)
        {
            TrackDeath(mPlayerId, 0);
        }
        if (bHasController)
        {
            Controller* pController = mCtrl;
            float fBuildup;
            ReadThrust(group, fBuildup);
            if (pController)
            {
                ((PlayerController*)pController)->SetMouseBuildup(fBuildup);
            }
        }
    }
    if (netLOD == 1)
    {
        ReadAngle(group, mPitchValue);
        for (int i = 0; i < 2; ++i)
        {
            if (mWeaponIndex[i] >= 0)
            {
                ReadWeapon(group, mWeapon[mWeaponIndex[i]]);
            }
        }
    }
    bool hasMedals;
    group.Read(hasMedals);
    if (hasMedals)
    {
        MedalsMgr* pMedals = mCharacter ? mCharacter->mMedalsMgr : 0;
        if (pMedals)
        {
            pMedals->ReadObject(group);
        }
        else
        {
            group.ReadBits(value, 16);
        }
    }
    PropagateTeam(mCharacter, GetTeam());
    SetNetLOD(0);
}

void EntitySoldier::ReadLateState(NetPktGroup& group)
{
    unsigned int value;
    bool bHasController;
    group.Read(bHasController);
    bool bActive;
    group.Read(bActive);
    if (bActive)
    {
        PblMatrix matrix;
        bool fullMatrix;
        group.Read(fullMatrix);
        if (fullMatrix)
        {
            ReadMatrix(group, matrix);
        }
        else
        {
            PblQuaternion q;
            float y;
            float s;
            ReadFixed(quatConvert, group, y);
            ReadFixed(quatConvert, group, s);
            PblVector3 position;
            ReadPositionVector(group, position);
            q._fX = 0.0f;
            q._fY = y;
            q._fZ = 0.0f;
            q._fS = s;
            matrix = PblMatrix(q, position);
        }
        PblVector3 velocity;
        ReadVelocity(group, velocity,
                   mClass->mJumpVerticalSpeed * 2.0f + mClass->mMaxSpeed + mClass->mJetJump, -1);
        Move(matrix, velocity);
        const PblVector3& position = static_cast<CollisionObject*>(this)->GetPosition();
        memcpy(&mLastPosition, &position, sizeof(position));
    }
    group.ReadBits(value, 4);
    mState = (SoldierState::SoldierState)value;
    bool grounded;
    group.Read(grounded);
    bool bFallTimer;
    group.Read(bFallTimer);
    group.ReadFixed(mStateTimer, 0.0f, 8.0f, 13);
    group.ReadBits(value, 4);
    mStanceIndex = value;
    if (grounded)
    {
        mFlags |= flags_isGrounded;
    }
    else
    {
        mFlags &= ~flags_isGrounded;
    }
    if (bFallTimer)
    {
        mFlags |= flags_fallTimer;
    }
    else
    {
        mFlags &= ~flags_fallTimer;
    }
    group.Read(mTargetInfo.mIsAiming);
    float fSwitch;
    ReadThrust(group, fSwitch);
    mControlMove = fSwitch;
    ReadThrust(group, fSwitch);
    mControlStrafe = fSwitch;
    ReadThrust(group, fSwitch);
    mControlTurn = fSwitch;
    ReadThrust(group, fSwitch);
    mControlPitch = fSwitch;
    mDamageOwner.mCharacter = ReadCharacter(group);
    group.ReadBits(*(unsigned int*)&mInputLockTime, 32);
    ReadSwitch(group, fSwitch);
    SetSwitch(fSwitch, 0);
    ReadTrigger(group, &mControlView);
    ReadTrigger(group, &mControlCrouch);
    ReadTrigger(group, &mControlSpecialMove);
    if (mClass->mJetFuelRechargeRate > 0.0f)
    {
        ReadJetFuel(group, mJetFuel);
    }
    bool hasOffense;
    group.Read(hasOffense);
    if (hasOffense)
    {
        group.ReadFixed(mBuffOffenseTimer, 0.0f, 350.0f, 16);
        group.ReadFixed(mBuffOffenseMult, 0.0f, 1.0f, 16);
    }
    else
    {
        mBuffOffenseTimer = 0.0f;
    }
    bool hasDefense;
    group.Read(hasDefense);
    if (hasDefense)
    {
        group.ReadFixed(mBuffDefenseTimer, 0.0f, 350.0f, 16);
        group.ReadFixed(mBuffDefenseMult, 0.0f, 1.0f, 16);
    }
    else
    {
        mBuffDefenseTimer = 0.0f;
    }
    bool hasHealthBuff;
    group.Read(hasHealthBuff);
    if (hasHealthBuff)
    {
        group.ReadFixed(mBuffHealthTimer, 0.0f, 350.0f, 16);
        group.ReadFixed(mBuffHealthRate, 0.0f, 1000.0f, 16);
    }
    else
    {
        mBuffHealthTimer = 0.0f;
    }
    bool hasDamageDebuff;
    group.Read(hasDamageDebuff);
    if (hasDamageDebuff)
    {
        group.ReadFixed(mDebuffDamageTimer, 0.0f, 350.0f, 16);
        group.ReadFixed(mDebuffDamageRate, 0.0f, 1000.0f, 16);
    }
    else
    {
        mDebuffDamageTimer = 0.0f;
    }
    bool hasSmolder;
    group.Read(hasSmolder);
    if (hasSmolder)
    {
        group.ReadFixed(mSmolderTimer, 0.0f, 350.0f, 16);
        group.ReadFixed(mSmolderDamageRate, 0.0f, 1000.0f, 16);
    }
    else
    {
        mSmolderTimer = 0.0f;
    }
    if (bActive)
    {
        bool collidedWithNonTerrain;
        group.Read(collidedWithNonTerrain);
        mLastCollidedWithNonTerrain = collidedWithNonTerrain;
        ReadPositionVector(group, mLastPosition);
        ReadUnitVector(group, mGroundNormal);
    }
    ReadThrust(group, mTurnBuildup);
    group.ReadFixed(mTurnAdjusted, -1.0f, 2.0f, 16);
    group.ReadFixed(mPitchAdjusted, -1.0f, 2.0f, 16);
    group.ReadFixed(mTurnAuto, -1.0f, 1.0f, 16);
    group.ReadFixed(mPitchAuto, -1.0f, 1.0f, 16);
    group.Read(mUsingTurnAdjusted);
    ReadTrigger(group, &mControlZoom);
    ReadTrigger(group, &mControlJump);
    if (bHasController)
    {
        Controller* pController = mCtrl;
        float fBuildup;
        ReadThrust(group, fBuildup);
        if (pController)
        {
            ((PlayerController*)pController)->SetMouseBuildup(fBuildup);
        }
    }
    ReadAngle(group, mPitchValue);
}

void CommandBuildingArmed::WriteObject(NetPktGroup& group, NetObjState* state)
{
    EntityBuildingArmed::WriteObject(group, state);
}

void CommandBuildingArmed::ReadObject(NetPktGroup& group, NetObjState* state)
{
    EntityBuildingArmed::ReadObject(group, state);
}

void CommandBuildingAnimatedArmed::WriteObject(NetPktGroup& group, NetObjState* state)
{
    EntityBuildingAnimatedArmed::WriteObject(group, state);
}

void CommandBuildingAnimatedArmed::ReadObject(NetPktGroup& group, NetObjState* state)
{
    EntityBuildingAnimatedArmed::ReadObject(group, state);
}

void EntityBuildingArmedDynamic::WriteObject(NetPktGroup& group, NetObjState* state)
{
    WriteMatrix(group, GetMatrix());
    EntityBuildingArmed::WriteObject(group, state);
}

void EntityBuildingArmedDynamic::ReadObject(NetPktGroup& group, NetObjState* state)
{
    PblMatrix matrix;
    ReadMatrix(group, matrix);
    SetMatrix(matrix);
    Deactivate();
    Activate();
    EntityBuildingArmed::ReadObject(group, state);
}

GameObject* PowerupStation::AddToClient()
{
    if (NetGame::IsOneWorld())
    {
        if (!NetGame::IsHost())
        {
            DeactivateThread();
            Thread::EnterClient();
            ActivateThread(0, PER_LOCAL_TURN);
            Thread::LeaveClient();
        }
        return this;
    }
    Deactivate();
    TargetManager::RemoveTarget(this);
    NetGame::EnterClient();
    EntityDesc desc;
    desc.mMatrix = GetMatrix();
    desc.mNameId = 0;
    desc.mPlayerId = -1;
    EntityGeometry* client = (EntityGeometry*)GetEntityClass()->Build(desc);
    PAAnimationGroup::ClientGeometryCreated(this, client);
    ((PowerupStation*)client)->mEffectRegion = mEffectRegion;
    client->Init();
    client->BuildEffects();
    NetGame::LeaveClient();
    return client->GetGameObject();
}

GameObject* EntityBuildingAnimatedArmed::AddToClient()
{
    if (NetGame::IsOneWorld())
    {
        return this;
    }
    Deactivate();
    TargetManager::RemoveTarget(this);
    NetGame::EnterClient();
    EntityDesc desc;
    desc.mMatrix = GetMatrix();
    desc.mNameId = 0;
    desc.mPlayerId = -1;
    EntityGeometry* client = (EntityGeometry*)GetEntityClass()->Build(desc);
    PAAnimationGroup::ClientGeometryCreated(this, client);
    client->Init();
    client->BuildEffects();
    NetGame::LeaveClient();
    return client->GetGameObject();
}

void NetEntityHologram::MoveToClient()
{
    Thread* thread = &_Thread;
    if (thread->IsThreadActive())
    {
        thread->DeactivateThread();
        thread->ActivateThread(0, PER_FRAME);
    }
    if (m_pLightBeam)
    {
        if (m_pLightBeam->IsEffectActive())
        {
            m_pLightBeam->DeactivateEffect();
            m_pLightBeam->ActivateEffect();
        }
    }
}

void NetEntityBuildingArmed::MoveToClient()
{
    if (m_pHologram)
    {
        static_cast<NetEntityHologram*>(m_pHologram)->MoveToClient();
    }
    for (int i = 0; i < mNumTurrets; ++i)
    {
        MountedTurret* turret = mTurret[i];
        for (int j = 0; j < turret->GetWeaponCount(); ++j)
        {
            Weapon* weapon = turret->GetWeaponPtr(j);
            weapon->DeactivateThread();
            weapon->ActivatePhysics();
        }
    }
}

void NetCommandBuilding::MoveToClient()
{
    CommandPost* post = mPost;
    if (post && post->IsThreadActive())
    {
        post->DeactivateThread();
        post->ActivateThread(-20, PER_TURN);
        if (post->m_pHologram)
        {
            static_cast<NetEntityHologram*>(post->m_pHologram)->MoveToClient();
        }
    }
}

void CommandBuilding::ReadObject(NetPktGroup& group, NetObjState*)
{
    unsigned int value;
    if (mMaxHealth < FLT_MAX)
    {
        float health;
        group.ReadFixed(health, 0.0f, mMaxHealth, 11);
        SetCurHealth(health, true, 0);
    }
    group.ReadBits(value, 1);
    mIsAlive = value;
    bool hasHealthType;
    group.Read(hasHealthType);
    if (hasHealthType)
    {
        group.ReadBits(value, 3);
        mHealthTypeForLockOn = value;
    }
    else
    {
        mHealthTypeForLockOn = 8;
    }
    group.ReadBits(value, 1);
    mIsShielded = value;
    group.ReadBits(value, 2);
    if (value != mState)
    {
        switch (value)
        {
        case EntityBuilding::STATE_ALIVE:
            static_cast<Damageable*>(this)->Respawn();
            break;
        case EntityBuilding::STATE_DEAD:
        case EntityBuilding::STATE_UNBUILT:
            EntityBuilding::Kill();
            if (mPost)
            {
                mPost->Kill();
            }
            break;
        case EntityBuilding::STATE_DYING:
            static_cast<Damageable*>(this)->Kill();
            break;
        }
    }
}

GameObject* EntityBuilding::AddToClient()
{
    if (NetGame::IsOneWorld())
    {
        if (!NetGame::IsHost())
        {
            NetGame::EnterClient();
            GameObjectClass* goc = GetGameObjectClass();
            for (int i = 0; i < 10; ++i)
            {
                const DamageEffectClass* damageClass = goc->GetDamageEffectClass(i);
                if (!damageClass)
                {
                    break;
                }
                if (!mDamageEffect[i])
                {
                    continue;
                }
                FLEffectClass* effectClass = FLEffect::Get(damageClass->mNameHash);
                if (!effectClass || effectClass->mType != 1)
                {
                    continue;
                }
                Thread* thread = mDamageEffect[i];
                if (thread->IsThreadActive())
                {
                    thread->DeactivateThread();
                    thread->ActivateThread(0, PER_FRAME);
                }
            }
            NetGame::LeaveClient();
        }
        return this;
    }
    Deactivate();
    TargetManager::RemoveTarget(this);
    NetGame::EnterClient();
    Activate();
    TargetManager::AddTarget(this, false);
    AddNetCollision(static_cast<CollisionObject*>(this));
    BuildEffects();
    NetGame::LeaveClient();
    return this;
}

GameObject* EntityBuildingArmed::AddToClient()
{
    if (NetGame::IsOneWorld())
    {
        if (!NetGame::IsHost())
        {
            DeactivatePhysics();
            const PblList<Controllable>& list = GetControllableList();
            for (PblList<Controllable>::Itor it(&list); it; ++it)
            {
                Controllable* control = it;
                control->ReleaseController();
            }
            NetGame::EnterClient();
            ActivatePhysics();
            for (PblList<Controllable>::Itor it(&list); it; ++it)
            {
                Controllable* control = it;
                control->SetupController();
            }
            static_cast<NetEntityBuildingArmed*>(this)->MoveToClient();
            NetGame::LeaveClient();
        }
        return this;
    }
    Deactivate();
    TargetManager::RemoveTarget(this);
    NetGame::EnterClient();
    EntityDesc desc;
    desc.mMatrix = static_cast<const CollisionObject*>(this)->GetMatrix();
    desc.mNameId = 0;
    desc.mPlayerId = -1;
    EntityGeometry* client = (EntityGeometry*)GetEntityClass()->Build(desc);
    PAAnimationGroup::ClientGeometryCreated(this, client);
    client->Init();
    client->BuildEffects();
    NetGame::LeaveClient();
    return client->GetGameObject();
}

GameObject* CommandBuilding::AddToClient()
{
    if (NetGame::IsOneWorld())
    {
        if (!NetGame::IsHost())
        {
            NetGame::EnterClient();
            static_cast<NetCommandBuilding*>(this)->MoveToClient();
            NetGame::LeaveClient();
        }
        return this;
    }
    Deactivate();
    TargetManager::RemoveTarget(this);
    NetGame::EnterClient();
    EntityDesc desc;
    desc.mMatrix = GetMatrix();
    desc.mNameId = 0;
    desc.mPlayerId = -1;
    CommandPost::ForceIndex(mPost->mPostIndex);
    CommandBuilding* client = (CommandBuilding*)GetEntityClass()->Build(desc);
    PAAnimationGroup::ClientGeometryCreated(this, client);
    client->SetTeam(mTeam);
    client->SetPerceivedTeam(mPerceivedTeam);
    client->mPost->CopyFrom(mPost);
    client->Init();
    client->BuildEffects();
    NetGame::LeaveClient();
    return client->GetGameObject();
}

GameObject* CommandWalker::AddToClient()
{
    if (NetGame::IsOneWorld())
    {
        return this;
    }
    Deactivate();
    TargetManager::RemoveTarget(this);
    NetGame::EnterClient();
    EntityDesc desc;
    desc.mMatrix = GetMatrix();
    desc.mNameId = mId;
    desc.mPlayerId = static_cast<const Controllable*>(this)->mPlayerId;
    CommandWalker* client = (CommandWalker*)GetEntityClass()->Build(desc);
    client->SetTeam(mTeam);
    client->mPerceivedTeam = mPerceivedTeam;
    client->mPost->CopyFrom(mPost);
    client->Init();
    client->BuildEffects();
    NetGame::LeaveClient();
    return client->GetGameObject();
}

GameObject* CommandHover::AddToClient()
{
    if (NetGame::IsOneWorld())
    {
        return this;
    }
    Deactivate();
    TargetManager::RemoveTarget(this);
    NetGame::EnterClient();
    EntityDesc desc;
    desc.mMatrix = GetMatrix();
    desc.mNameId = mId;
    desc.mPlayerId = static_cast<const Controllable*>(this)->mPlayerId;
    CommandHover* client = (CommandHover*)GetEntityClass()->Build(desc);
    client->SetTeam(mTeam);
    client->mPerceivedTeam = mPerceivedTeam;
    client->mPost->CopyFrom(mPost);
    client->Init();
    client->BuildEffects();
    NetGame::LeaveClient();
    return client->GetGameObject();
}

GameObject* CommandBuildingArmed::AddToClient()
{
    if (NetGame::IsOneWorld())
    {
        return this;
    }
    Deactivate();
    TargetManager::RemoveTarget(this);
    NetGame::EnterClient();
    EntityDesc desc;
    desc.mMatrix = GetMatrix();
    desc.mNameId = mId;
    CommandBuildingArmed* client = (CommandBuildingArmed*)GetEntityClass()->Build(desc);
    PAAnimationGroup::ClientGeometryCreated(this, client);
    client->SetTeam(mTeam);
    client->SetPerceivedTeam(mPerceivedTeam);
    client->mPost->CopyFrom(mPost);
    client->Init();
    client->BuildEffects();
    NetGame::LeaveClient();
    return client->GetGameObject();
}

GameObject* CommandBuildingAnimatedArmed::AddToClient()
{
    if (NetGame::IsOneWorld())
    {
        return this;
    }
    Deactivate();
    TargetManager::RemoveTarget(this);
    NetGame::EnterClient();
    EntityDesc desc;
    desc.mMatrix = GetMatrix();
    desc.mNameId = mId;
    CommandBuildingAnimatedArmed* client = (CommandBuildingAnimatedArmed*)GetEntityClass()->Build(desc);
    PAAnimationGroup::ClientGeometryCreated(this, client);
    client->SetTeam(mTeam);
    client->SetPerceivedTeam(mPerceivedTeam);
    client->mPost->CopyFrom(mPost);
    client->Init();
    client->BuildEffects();
    NetGame::LeaveClient();
    return client->GetGameObject();
}
