#include <d3dx9math.h>
#include "RedSkeleton.h"
#include "PebbleFL/Common/PblVector.h"
#include "RedPose.h"
#include "PebbleFL/Common/PblChunk.h"
#include "PebbleFL/Common/PblFile.h"
#include <new>

RedSkeleton* RedSkeleton::s_pCurrentSkeleton;

PblHashTable<RedSkeleton, 512> RedSkeleton::_HashTable;

PblMatrix* RedSkeleton::GetBoneMatrixByName(unsigned int uiName) const
{
    for (unsigned int i = 0; i < m_uiNumBones; ++i)
    {
        if (m_auiNameHash[i] == uiName)
        {
            return &m_amDefaultPose[i];
        }
    }
    return 0;
}

PblMatrix* RedSkeleton::GetInvBoneMatrixByName(unsigned int uiName) const
{
    const RedSkeleton* pSkeleton = (const RedSkeleton*)this;
    for (unsigned int i = 0; i < pSkeleton->m_uiNumBones; ++i)
    {
        if (pSkeleton->m_auiNameHash[i] == uiName)
        {
            return &pSkeleton->m_amDefaultPoseInv[i];
        }
    }
    return 0;
}

void RedSkeleton::GetSkinMatrices(PblMatrix* pMatrices, const unsigned char* pIndices,
                                  unsigned int uiCount) const
{
    for (unsigned int i = 0; i < uiCount; ++i)
    {
        pMatrices[i] = m_amDefaultPoseInv[pIndices[i]];
    }
}

RedSkeleton* RedSkeleton::Read(PblFileChunk& chunk)
{
    RedSkeleton* pSkeleton = new RedSkeleton;
    pSkeleton->_Read(chunk);
    s_pCurrentSkeleton = pSkeleton;
    return pSkeleton;
}

void RedSkeleton::SetupPose(RedPose& pose) const
{
    for (unsigned int i = 0; i < m_uiNumBones; ++i)
    {
        if (m_auiNameHash[i] && !pose.Find(m_auiNameHash[i]))
        {
            pose.Store(m_auiNameHash[i], &m_amDefaultPose[i]);
        }
    }
}

unsigned int RedSkeleton::_PostProcess(const PblMatrix& mParent, unsigned int uiBone)
{
    unsigned int uiCount = 1;
    m_amDefaultPose[uiBone] = m_amDefaultPose[uiBone] * mParent;
    m_amDefaultPoseInv[uiBone] = m_amDefaultPose[uiBone].GetInverseFast();
    for (int iChild = m_aConnections[uiBone].iChild; iChild >= 0;
         iChild = m_aConnections[iChild].iSibling)
    {
        uiCount += _PostProcess(m_amDefaultPose[uiBone], iChild);
    }
    return uiCount;
}

void RedSkeleton::_Read(PblFileChunk& chunk)
{
    char acName[256];

    m_uiNumBones = 0;
    while (!chunk.IsDone())
    {
        PblFileChunk child = chunk.ReadNextChild();
        switch (child._iId)
        {
        case CHUNK_ID('I', 'N', 'F', 'O'):
        {
            child.ReadString(acName, sizeof(acName));
            m_uiNameHash = PblHash(acName);
            m_uiNumBones = child._pFile->Read32();

            if (m_uiNumBones)
            {
                m_amDefaultPose = new PblMatrix[m_uiNumBones];
                m_amDefaultPoseInv = new PblMatrix[m_uiNumBones];
                m_aConnections = new Connection[m_uiNumBones];
                m_auiNameHash = new unsigned int[m_uiNumBones];
            }
            for (unsigned int i = 0; i < m_uiNumBones; ++i)
            {
                m_aConnections[i].Reset();
            }
            break;
        }
        case CHUNK_ID('N', 'A', 'M', 'E'):
            for (unsigned int i = 0; i < m_uiNumBones; ++i)
            {
                child.ReadString(acName, sizeof(acName));
                m_auiNameHash[i] = PblTEMPHash(acName);
            }
            break;
        case CHUNK_ID('X', 'F', 'R', 'M'):
            for (unsigned int i = 0; i < m_uiNumBones; ++i)
            {
                PblMatrix m;
                m.m[0][0] = child._pFile->ReadFloat();
                m.m[0][1] = child._pFile->ReadFloat();
                m.m[0][2] = child._pFile->ReadFloat();
                m.m[1][0] = child._pFile->ReadFloat();
                m.m[1][1] = child._pFile->ReadFloat();
                m.m[1][2] = child._pFile->ReadFloat();
                m.m[2][0] = child._pFile->ReadFloat();
                m.m[2][1] = child._pFile->ReadFloat();
                m.m[2][2] = child._pFile->ReadFloat();
                m.m[3][0] = child._pFile->ReadFloat();
                m.m[3][1] = child._pFile->ReadFloat();
                m.m[3][2] = child._pFile->ReadFloat();
                m.m[0][3] = 0.0f;
                m.m[1][3] = 0.0f;
                m.m[2][3] = 0.0f;
                m.m[3][3] = 1.0f;
                m_amDefaultPose[i] = m;
            }
            break;
        case CHUNK_ID('P', 'R', 'N', 'T'):
            for (unsigned int i = 0; i < m_uiNumBones; ++i)
            {
                child.ReadString(acName, sizeof(acName));
                unsigned int uiParentHash = PblTEMPHash(acName);
                for (unsigned int j = 0; j < m_uiNumBones; ++j)
                {
                    if (m_auiNameHash[j] == uiParentHash)
                    {
                        m_aConnections[i].iParent = (char)j;
                        m_aConnections[i].iSibling = m_aConnections[j].iChild;
                        m_aConnections[j].iChild = (char)i;
                        break;
                    }
                }
            }
            break;
        }
    }
    _PostProcess(gMatrixIdentity, 0);
}
