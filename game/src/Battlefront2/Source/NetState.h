#pragma once

#include <stddef.h>

#include "Aimer.h"
#include "AmmoCounter.h"
#include "Character.h"
#include "Controllable.h"
#include "EnergyBar.h"
#include "NetPacket.h"
#include "ParticleEmitterObject.h"
#include "WeaponCannonInstance.h"
#include "WeaponMeleeInstance.h"

class GameModel;
class Team;
class EntityBuildingArmed;
class EntityHologram;
class CommandBuilding;
class CommandWalker;
class NetObjState;
class WeaponMelee;

void BeginNetLOD();
Team* ReadTeam(NetPktGroup& group);
void WriteString(NetPktGroup& group, const char* text, unsigned int capacity);
void ReadString(NetPktGroup& group, char* text, unsigned int capacity);

void __fastcall PropagateTeam(Character* pCharacter, int iTeam);
void WriteEntityClass(NetPktGroup& group, const EntityClass* pClass);
void WriteWeaponClass(NetPktGroup& group, const WeaponClass* pClass);

class NetTrigger : public Trigger
{
public:
    void Write(NetPktGroup& group);
    void Read(NetPktGroup& group);
};

void WriteTrigger(NetPktGroup& group, Trigger* pTrigger);
void ReadTrigger(NetPktGroup& group, Trigger* pTrigger);
void WriteSwitch(NetPktGroup& group, float value);
void ReadSwitch(NetPktGroup& group, float& value);
void WriteJetFuel(NetPktGroup& group, float value);
void ReadJetFuel(NetPktGroup& group, float& value);

#include "GameObject.h"

unsigned int GetUniqObjectId(const GameObject* pObject);
int GetUniqObjectBits();
GameObject* FindClientObject(unsigned int uId);

#include "WeaponDisguise.h"
#include "WeaponMeleeThrow.h"
#include "WeaponDispenser.h"
#include "WeaponDetonator.h"
#include "WeaponRemote.h"
#include "WeaponGrenade.h"
#include "WeaponInvisibility.h"
#include "WeaponLaser.h"
#include "WeaponLauncher.h"
#include "WeaponTowCable.h"
#include "WeaponAreaEffect.h"
