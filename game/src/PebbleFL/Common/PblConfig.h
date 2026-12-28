#pragma once

#include "PblChunk.h"
#include "PblHashTable.h"
#include "PblMath.h"

class PblConfig
{
public:

    PblConfig(PblFileChunk& chunk);

    unsigned int GetNameHash() const { return m_uiNameHash; }

    class Data
    {
    public:

        unsigned int GetId() const { return m_uiId; }

        unsigned int GetNumArgs() const { return m_uiNumArgs; }

        unsigned int GetUint32Arg(unsigned int i) const
        {
            return (unsigned int)*(const float*)&m_auiArgs[i];
        }

        int GetInt32Arg(unsigned int i) const
        {
            return (int)*(const float*)&m_auiArgs[i];
        }

        float GetFloatArg(unsigned int i) const
        {
            return *(const float*)&m_auiArgs[i];
        }

        const char* GetStringArg(unsigned int i) const
        {
            return (const char*)m_auiArgs + m_auiArgs[i];
        }

        bool GetBoolArg(unsigned int i) const { return GetFloatArg(i) != 0.0f; }

        unsigned char GetUint8Arg(unsigned int i) const
        {
            return (unsigned char)(int)Clamp(GetFloatArg(i), 0.0f, 255.0f);
        }

        bool IsStringArg(unsigned int i) const
        {
            return i < m_uiNumArgs && m_auiArgs[i] >= m_uiNumArgs * 4 && m_auiArgs[i] < 0x200;
        }

        bool IsFloatArg(unsigned int i) const { return i < m_uiNumArgs; }

        unsigned int m_uiId;
        unsigned int m_uiNumArgs;
        unsigned int m_auiArgs[128];
    };

    bool IsDone() const { return m_pChunk->IsDone(); }

    bool IsScopeNext() const
    {
        return !m_pChunk->IsDone() && m_pChunk->PeekNextChildId() == CHUNK_ID('S', 'C', 'O', 'P');
    }

    Data ReadNextData();

    PblConfig(const PblConfig& config, bool bShareChunk);

    PblConfig ReadNextScope();

private:

    PblConfig(unsigned int uiNameHash, PblFileChunk& chunk);

public:

    PblFileChunk m_Chunk;
    PblFileChunk* m_pChunk;
    PblFileChunk m_CurrentChild;
    unsigned int m_uiNameHash;
};

class PblConfigSR
{
public:
    PblConfigSR(PblConfig::Data& data, const char* pcName)
        : data_(data), hash_(PblHash(pcName)) {}

    bool GetNode(const PblConfig::Data& data) { return data.GetId() == hash_; }

    PblConfig::Data& data_;
    unsigned int hash_;
};
