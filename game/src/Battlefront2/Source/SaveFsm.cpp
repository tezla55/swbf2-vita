#include <stdarg.h>

#include "SaveFsm.h"
#include "PebbleFL/Common/PblJournal.h"
#include "PebbleFL/Common/PblUnicode.h"
#include "RedEngineFL/Interface/RedInterfaceElement.h"
#include "RedEngineFL/Interface/RedTextElement.h"
#include "LuaHelper.h"
#include "PebbleFL/Common/PblHashTable.h"

extern void* GetNextSaveFile(void* pDevice);
extern void sub_631640();
extern unsigned int CalcCRC(void const* pData, unsigned int uiSize, unsigned int uiSeed);
namespace RedLocalizeDB
{
const unsigned short* Find(unsigned int uiHash, bool bNullIfMissing);
}

static int SafeLocalizeSPrintf(unsigned short* dst, unsigned int aDstLen, const char* fmt, ...)
{
    const unsigned short* lfmt = RedLocalizeDB::Find(PblHash(fmt), false);
    if (!lfmt)
    {
        PblUnicode::ustrncnv(dst, fmt, aDstLen);
        return 0;
    }

    va_list args;
    va_start(args, fmt);
    int nwritten = PblUnicode::uvsnprintf(dst, (unsigned int)-1, lfmt, args);
    va_end(args);
    return nwritten;
}
unsigned short* SafeLocalizeStrcpy(unsigned short* pusDest, char const* pcSrc, unsigned int uiSize);

namespace RedLocalizeDB
{
const unsigned short* Find(unsigned int uiHash, bool bNullIfMissing);
}

unsigned int Hash16(unsigned short const* pusString)
{
    if (!pusString || !*pusString)
    {
        return 0;
    }
    unsigned int uHash = 0x811C9DC5u;
    while (*pusString)
    {
        uHash ^= *pusString++;
        uHash *= 0x01000193u;
    }
    return uHash;
}

SaveFsm::SaveFsm()
{
    mCurState = 1;
    mNextState = 2;
    mCurSaveFile = 0;
    mLoadQueueCnt = 0;
    mXBOXTotalFreeNeeded = -1;
    mXBOXAdditionalFreeNeeded = -1;
}

bool SaveFsm::IsDone() const
{
    int iState = mCurState;
    return iState == 1 || iState == 100 || iState == 2 || iState == 3 || iState == 4;
}

void SaveFsm::StartPreOp(bool bAllowFormat, unsigned int uiCheckFreeBytes,
                          unsigned int uiCheckFreeFiles, unsigned short const* pusFailOpStr,
                          bool bSilentFail, bool bNoFileList, bool bUseIMCMsg, bool bIsPreLoad)
{
    m_preop_AllowFormat = bAllowFormat;
    m_preop_CheckFreeBytes = uiCheckFreeBytes;
    m_preop_CheckFreeFiles = uiCheckFreeFiles;
    m_preop_SilentFail = bSilentFail;
    m_preop_NoFileList = bNoFileList;
    m_preop_UseIMCMsg = bUseIMCMsg;
    m_preop_bIsPreLoad = bIsPreLoad;
    PblUnicode::ustrlcpy((unsigned short*)mFailOpStr, pusFailOpStr, 64);
    SetNextState(8);
}

void SaveFsm::EmptyQueue()
{
    mLoadQueueCnt = 0;
}

void SaveFsm::QueueFile(unsigned short const* pusFilename, void* pDest, unsigned int uiSize,
                         int iType, SaveFsmQueueOp eOp)
{
    if (mLoadQueueCnt < MAX_LOAD_QUEUE)
    {
        PblUnicode::ustrlcpy((unsigned short*)mLoadFilename[mLoadQueueCnt], pusFilename, 66);
        mLoadDest[mLoadQueueCnt] = pDest;
        mLoadSize[mLoadQueueCnt] = uiSize;
        mLoadType[mLoadQueueCnt] = iType;
        mLoadOp[mLoadQueueCnt] = eOp;
        ++mLoadQueueCnt;
    }
}

void SaveFsm::ProcessQueuedFiles()
{
    SetNextState(31);
}

bool SaveFsm::InputAccept(int iAnswer)
{
    mLoadSavePopupAnswer = iAnswer;
    return true;
}

SaveFile* SaveFsm::GetNextFile()
{
    return (SaveFile*)GetNextSaveFile(&mSaveDevice);
}

void SaveFsm::MarkMemoryCard()
{
    mSaveDevice.MarkMemoryCard();
}

bool SaveFsm::CheckMemoryCardMark()
{
    return mSaveDevice.CheckMemoryCardMark();
}

bool SaveFsm::IsMemoryCardUnformatted()
{
    if (mSaveDevice.GetStatus() == -4)
    {
        return true;
    }
    return false;
}

bool SaveFsm::IsDeviceInsertted()
{
    if (mSaveDevice.GetStatus() == -2)
    {
        return false;
    }
    return true;
}

void SaveFsm::ResetFileIterator()
{
    mSaveDevice.ResetFileIterator();
}

void SaveFsm::EnterState()
{
    switch (mCurState)
    {
    case 5: Enter_InitialMemcardCheck(); return;
    case 6: Enter_InitialMemcardCheck_CheckProfile(); return;
    case 7: Enter_InitialMemcardCheck_Error(); return;
    case 8: Enter_PreOp(); return;
    case 9: Enter_PreOp_Error(); return;
    case 10: Enter_PreOp_ConfirmDashboard(); return;
    case 12: Enter_PreOp_Format_Prompt(); return;
    case 13: Enter_PreOp_Format(); return;
    case 14: Enter_Save_CheckExist(); return;
    case 15: Enter_Save_Overwrite(); return;
    case 16: Enter_Save_Create(); return;
    case 17: Enter_Save_Open(); return;
    case 18: Enter_Save_WriteChecksum(); return;
    case 19: Enter_Save_WriteData(); return;
    case 20: Enter_Save_Close(); return;
    case 21: Enter_Save_Error(); return;
    case 22: Enter_Save_TooManyFiles(); return;
    case 23: Enter_Load_Start(); return;
    case 24: Enter_Load_Open(); return;
    case 25: Enter_Load_ReadChecksum(); return;
    case 26: Enter_Load_ReadData(); return;
    case 27: Enter_Load_Close(); return;
    case 28: Enter_Load_Error(); return;
    case 29: Enter_Delete(); return;
    case 30: Enter_Delete_Error(); return;
    case 31: Enter_ProcessLastQueuedFile(); return;
    default: return;
    }
}

void SaveFsm::ExitState()
{
}

void SaveFsm::UpdateState(float fDeltaTime)
{
    switch (mCurState)
    {
    case 5:    break;
    case 6:    Update_InitialMemcardCheck_CheckProfile(); break;
    case 7:    Update_InitialMemcardCheck_Error();        break;
    case 9:    Update_PreOp_Error();                      break;
    case 0xA:  Update_PreOp_ConfirmDashboard();           break;
    case 0xB:  Update_PreOp_Filelist();                   break;
    case 0xC:  Update_PreOp_Format_Prompt();              break;
    case 0xD:  Update_PreOp_Format();                     break;
    case 0xF:  Update_Save_Overwrite();                   break;
    case 0x10: Update_Save_Create();                      break;
    case 0x11: Update_Save_Open();                        break;
    case 0x12: Update_Save_WriteChecksum();                break;
    case 0x13: Update_Save_WriteData();                    break;
    case 0x14: Update_Save_Close();                        break;
    case 0x15: Update_Save_Error();                        break;
    case 0x16: Update_Save_TooManyFiles();                 break;
    case 0x18: Update_Load_Open();                          break;
    case 0x19: Update_Load_ReadChecksum();                  break;
    case 0x1A: Update_Load_ReadData();                      break;
    case 0x1B: Update_Load_Close();                        break;
    case 0x1C: Update_Load_Error();                         break;
    case 0x1D: Update_Delete();                             break;
    case 0x1E: Update_Delete_Error();                       break;
    default:   return;
    }
}

void SaveFsm::Enter_InitialMemcardCheck()
{
    mErrorSuccess = false;
    int iResult = mSaveDevice.GetStatus();
    if (iResult == -2)
    {
        SetNextState(3);
        return;
    }
    if (iResult == -4)
    {
        SetNextState(3);
        return;
    }
    int iNeeded = (int)SaveDevice::BytesToBlocks(0x1800);
    unsigned int uiNeeded = 35;
    if (iNeeded > 35)
    {
        uiNeeded = iNeeded;
    }
    unsigned int uiFree = mSaveDevice.GetFreeSpace();
    if (uiFree < uiNeeded)
    {
        mXBOXAdditionalFreeNeeded = uiNeeded - uiFree;
        mXBOXTotalFreeNeeded = uiNeeded >> 10;
        SetNextState(6);
        return;
    }
    SetNextState(3);
}

void SaveFsm::Enter_InitialMemcardCheck_CheckProfile()
{
    if (mSaveDevice.StartRefreshFileList())
    {
        SafeLocalizeStrcpy(mMsgStr1, "ifs.loadsave_pc.save08", 400);
        SafeLocalizeStrcpy(mBtnB, "common.ok", 100);
        mBtns = 2;
        mBtnDefault = 2;
        SetNextState(7);
    }
    else
    {
        SafeLocalizeStrcpy(mMsgStr1, "ifs.loadsave_pc.save19", 400);
        mBtns = 0;
        ShowLoadSavePopup(true);
    }
}

void SaveFsm::Enter_InitialMemcardCheck_Error()
{
    mLoadSavePopupAnswer = -1;
    ShowLoadSavePopup(true);
}

void SaveFsm::Enter_PreOp_Error()
{
    if (m_preop_SilentFail)
    {
        SetNextState(4);
    }
    else
    {
        mLoadSavePopupAnswer = -1;
        ShowLoadSavePopup(true);
    }
}

void SaveFsm::Enter_PreOp_ConfirmDashboard()
{
    mLoadSavePopupAnswer = -1;
    ShowLoadSavePopup(true);
}

void SaveFsm::Enter_PreOp_Format_Prompt()
{
    SafeLocalizeSPrintf(mMsgStr1, 400, "ifs.loadsave_pc.save10", mFailOpStr);
    SafeLocalizeStrcpy(mBtnB, "common.no", 100);
    SafeLocalizeStrcpy(mBtnC, "common.yes", 100);
    mBtns = 6;
    mBtnDefault = 2;
    mLoadSavePopupAnswer = -1;
    ShowLoadSavePopup(true);
}

void SaveFsm::Enter_PreOp_Format()
{
    SafeLocalizeStrcpy(mMsgStr1, "ifs.loadsave_pc.save11", 400);
    mBtns = 0;
    ShowLoadSavePopup(true);
    int iResult = mSaveDevice.GetStatus();
    if (iResult != -4)
    {
        if (iResult == -2)
        {
            SafeLocalizeSPrintf(mMsgStr1, 400, "ifs.loadsave_pc.save04", RedLocalizeDB::Find(0x7CF9A572u  , false));
        }
        else
        {
            SafeLocalizeSPrintf(mMsgStr1, 400, "ifs.loadsave_pc.save13", RedLocalizeDB::Find(0x7CF9A572u  , false));
        }
        SafeLocalizeStrcpy(mBtnB, "common.ok", 100);
    }
    else
    {
        int iFormat = mSaveDevice.StartFormat();
        if (iFormat == 1)
        {
            return;
        }
        if (iFormat == 0)
        {
            return;
        }
        SafeLocalizeSPrintf(mMsgStr1, 400, "ifs.loadsave_pc.save13", RedLocalizeDB::Find(0x7CF9A572u  , false));
        SafeLocalizeStrcpy(mBtnB, "common.ok", 100);
    }
    mBtns = 2;
    mBtnDefault = 2;
    SetNextState(9);
}

void SaveFsm::Enter_Save_CheckExist()
{
    mSaveErrorAfterClose = false;
    int iType = mLoadType[mLoadQueueCnt - 1];
    if (!iType)
    {
        SetNextState(0x11);
        return;
    }
    mCurSaveFile = mSaveDevice.FindFileInList(mLoadFilename[mLoadQueueCnt - 1], iType);
    sub_631640();
    if (mCurSaveFile)
    {
        SetNextState(0x11);
    }
    else
    {
        SetNextState(0x10);
    }
}

void SaveFsm::Enter_Save_Overwrite()
{
    SafeLocalizeStrcpy(mMsgStr1, "ifs.loadsave_pc.save14", 400);
    SafeLocalizeStrcpy(mBtnA, "ifs.loadsave_pc.yes", 100);
    SafeLocalizeStrcpy(mBtnB, "ifs.loadsave_pc.no", 100);
    mBtns = 3;
    mBtnDefault = 2;
    mLoadSavePopupAnswer = -1;
    ShowLoadSavePopup(true);
}

void SaveFsm::Enter_Save_Create()
{
    SafeLocalizeStrcpy(mMsgStr1, "ifs.loadsave_pc.save15", 400);
    mBtns = 0;
    mLoadSavePopupAnswer = -1;
    ShowLoadSavePopup(true);
    int iResult = mSaveDevice.StartCreateFile(mLoadFilename[mLoadQueueCnt - 1], mLoadType[mLoadQueueCnt - 1]);
    if (iResult != 0 && iResult != 1)
    {
        if (iResult == -6)
        {
            SetNextState(22);
        }
        else
        {
            SetNextState(21);
        }
    }
}

void SaveFsm::Enter_Save_Open()
{
    SafeLocalizeStrcpy(mMsgStr1, "ifs.loadsave_pc.save15", 400);
    mBtns = 0;
    ShowLoadSavePopup(true);
    mCurSaveFile = mSaveDevice.FindFileInList(mLoadFilename[mLoadQueueCnt - 1], mLoadType[mLoadQueueCnt - 1]);
    sub_631640();
    if (mCurSaveFile)
    {
        int iResult = mSaveDevice.StartOpenFile(*mCurSaveFile, false);
        if (iResult == 0 || iResult == 1)
        {
            return;
        }
    }
    SetNextState(21);
}

void SaveFsm::Enter_Save_WriteChecksum()
{
    int iIdx = mLoadQueueCnt - 1;
    if (!mLoadType[iIdx])
    {
        SetNextState(0x13);
        return;
    }
    mChecksum = CalcCRC(mLoadDest[iIdx], mLoadSize[iIdx], 0);
    int iResult = mSaveDevice.StartWriteFile(*mCurSaveFile, &mChecksum, CRC_SIZE);
    if (iResult != 1 && iResult != 0)
    {
        mSaveErrorAfterClose = true;
        SetNextState(0x14);
    }
}

void SaveFsm::Enter_Save_WriteData()
{
    int iIdx = mLoadQueueCnt - 1;
    int iResult = mSaveDevice.StartWriteFile(*mCurSaveFile, mLoadDest[iIdx], mLoadSize[iIdx]);
    if (iResult == 1 || iResult == 0)
    {
        return;
    }
    mSaveErrorAfterClose = true;
    SetNextState(0x14);
}

void SaveFsm::Enter_Save_Close()
{
    int iResult = mSaveDevice.StartCloseFile(*mCurSaveFile, false);
    if (iResult != 0 && iResult != 1)
    {
        SetNextState(21);
    }
}

void SaveFsm::Enter_Save_Error()
{
    SafeLocalizeStrcpy(mMsgStr1, "ifs.loadsave_pc.save16", 400);
    SafeLocalizeStrcpy(mBtnB, "ifs.loadsave_pc.ok", 100);
    mBtns = 2;
    mBtnDefault = 2;
    mLoadSavePopupAnswer = -1;
    ShowLoadSavePopup(true);
}

void SaveFsm::Enter_Save_TooManyFiles()
{
    SafeLocalizeStrcpy(mMsgStr1, "ifs.loadsave_pc.save03", 400);
    SafeLocalizeStrcpy(mBtnB, "common.ok", 100);
    mBtns = 2;
    mBtnDefault = 2;
    mLoadSavePopupAnswer = -1;
    ShowLoadSavePopup(true);
}

void SaveFsm::Enter_Load_Start()
{
    mLoadErrorAfterClose = false;
    SafeLocalizeStrcpy(mMsgStr1, "ifs.loadsave_pc.save18", 400);
    mBtns = 0;
    ShowLoadSavePopup(true);
    mCurSaveFile = mSaveDevice.FindFileInList(mLoadFilename[mLoadQueueCnt - 1], mLoadType[mLoadQueueCnt - 1]);
    sub_631640();
    if (mCurSaveFile)
    {
        SetNextState(24);
    }
    else
    {
        SetNextState(28);
    }
}

void SaveFsm::Enter_Load_Open()
{
    int iResult = mSaveDevice.StartOpenFile(*mCurSaveFile, false);
    if (iResult != 0 && iResult != 1)
    {
        SetNextState(28);
    }
}

void SaveFsm::Enter_Load_ReadChecksum()
{
    int iResult = mSaveDevice.StartReadFile(*mCurSaveFile, &mChecksum, CRC_SIZE);
    if (iResult == 1 || iResult == 0)
    {
        return;
    }
    mLoadErrorAfterClose = true;
    SetNextState(27);
}

void SaveFsm::Enter_Load_ReadData()
{
    int iIdx = mLoadQueueCnt - 1;
    int iResult = mSaveDevice.StartReadFile(*mCurSaveFile, mLoadDest[iIdx], mLoadSize[iIdx]);
    if (iResult == 1 || iResult == 0)
    {
        return;
    }
    mLoadErrorAfterClose = true;
    SetNextState(27);
}

void SaveFsm::Enter_Load_Close()
{
    int iResult = mSaveDevice.StartCloseFile(*mCurSaveFile, false);
    if (iResult != 0 && iResult != 1)
    {
        SetNextState(28);
    }
}

void SaveFsm::Enter_Load_Error()
{
    SafeLocalizeStrcpy(mMsgStr1, "ifs.loadsave_pc.save17", 400);
    SafeLocalizeStrcpy(mBtnA, "ifs.loadsave_pc.ok", 100);
    mBtns = 1;
    mBtnDefault = 1;
    mLoadSavePopupAnswer = -1;
    ShowLoadSavePopup(true);
}

void SaveFsm::Enter_Delete()
{
    mLoadErrorAfterClose = false;
    if (mLoadOp[mLoadQueueCnt - 1] == QOP_SILENTDELETE)
    {
        SafeLocalizeStrcpy(mMsgStr1, "ifs.loadsave_pc.save15", 400);
    }
    else
    {
        SafeLocalizeStrcpy(mMsgStr1, "ifs.loadsave_pc.save22", 400);
    }
    mBtns = 0;
    ShowLoadSavePopup(true);
    mCurSaveFile = mSaveDevice.FindFileInList(mLoadFilename[mLoadQueueCnt - 1], mLoadType[mLoadQueueCnt - 1]);
    sub_631640();
    if (mCurSaveFile)
    {
        int iResult = mSaveDevice.StartDeleteFile(mLoadFilename[mLoadQueueCnt - 1], mLoadType[mLoadQueueCnt - 1], 0);
        if (iResult == 0 || iResult == 1)
        {
            return;
        }
    }
    SetNextState(30);
}

void SaveFsm::Enter_Delete_Error()
{
    SafeLocalizeStrcpy(mMsgStr1, "ifs.loadsave_pc.save23", 400);
    SafeLocalizeStrcpy(mBtnA, "ifs.loadsave_pc.ok", 100);
    mBtns = 1;
    mBtnDefault = 1;
    mLoadSavePopupAnswer = -1;
    ShowLoadSavePopup(true);
}

bool SaveFsm::Enter_ProcessLastQueuedFile()
{
    int iCnt = mLoadQueueCnt;
    if (!iCnt)
    {
        SetNextState(3);
        return true;
    }
    switch (mLoadOp[iCnt - 1])
    {
    case 0: SetNextState(23); break;
    case 1: SetNextState(14); break;
    case 2:
    case 3: SetNextState(29); break;
    default: break;
    }
    return true;
}

void SaveFsm::Enter_PreOp()
{
    SafeLocalizeStrcpy(mMsgStr1, "ifs.loadsave_pc.save19", 400);
    mBtns = 0;
    ShowLoadSavePopup(true);

    int iResult = mSaveDevice.GetStatus();
    if (iResult == -2)
    {
        SafeLocalizeSPrintf(mMsgStr1, 400, "ifs.loadsave_pc.save04", mFailOpStr);
        SafeLocalizeStrcpy(mBtnB, "common.ok", 100);
        mBtns = 2;
        mBtnDefault = 2;
        SetNextState(9);
        return;
    }
    if (iResult == -4)
    {
        if (m_preop_AllowFormat)
        {
            SetNextState(0xC);
        }
        else
        {
            SafeLocalizeSPrintf(mMsgStr1, 400, "ifs.loadsave_pc.save05", mFailOpStr);
            SafeLocalizeStrcpy(mBtnB, "common.ok", 100);
            mBtns = 2;
            mBtnDefault = 2;
            SetNextState(9);
        }
        return;
    }

    if (m_preop_CheckFreeBytes)
    {
        int iNeeded = (int)SaveDevice::BytesToBlocks(m_preop_CheckFreeBytes);
        unsigned int uiNeeded = 3;
        if (iNeeded > 3)
        {
            uiNeeded = iNeeded;
        }
        unsigned int uiFree = mSaveDevice.GetFreeSpace();
        if (uiFree < uiNeeded)
        {
            mXBOXAdditionalFreeNeeded = uiNeeded - uiFree;
            mXBOXTotalFreeNeeded = 3 * (uiNeeded >> 10);
            if (!m_preop_UseIMCMsg)
            {

                SafeLocalizeSPrintf(mMsgStr1, 400, "ifs.loadsave_pc.save06", mFailOpStr, mXBOXAdditionalFreeNeeded);
                SafeLocalizeStrcpy(mBtnB, "common.ok", 100);
                mBtns = 2;
                mBtnDefault = 2;
            }
            else
            {
                SafeLocalizeSPrintf(mMsgStr1, 400, "ifs.loadsave_pc.save02", uiNeeded - uiFree);
                SafeLocalizeStrcpy(mBtnA, "ifs.loadsave_pc.freemoreblocks", 100);
                SafeLocalizeStrcpy(mBtnB, "ifs.loadsave_pc.continue", 100);
                mBtns = 3;
                mBtnDefault = 2;
            }
            SetNextState(9);
            return;
        }
    }

    if (m_preop_NoFileList)
    {
        SetNextState(3);
    }
    else if (mSaveDevice.StartRefreshFileList())
    {
        SafeLocalizeStrcpy(mMsgStr1, "ifs.loadsave_pc.save08", 400);
        SafeLocalizeStrcpy(mBtnB, "common.ok", 100);
        mBtns = 2;
        mBtnDefault = 2;
        SetNextState(9);
    }
    else
    {
        SetNextState(0xB);
    }
}

void SaveFsm::Update_InitialMemcardCheck_CheckProfile()
{
    int iResult = mSaveDevice.CycleRefreshFileList();
    if (iResult == 1)
    {
        return;
    }
    if (iResult)
    {
        SafeLocalizeStrcpy(mMsgStr1, "ifs.loadsave_pc.save09", 400);
        SafeLocalizeStrcpy(mBtnB, "common.ok", 100);
        mBtns = 2;
        mBtnDefault = 2;
        SetNextState(7);
        return;
    }

    mSaveDevice.ResetFileIterator();
    void* pSlot = GetNextSaveFile(&mSaveDevice);
    bool bFlag1 = false, bFlag2 = false, bFlag3 = false;
    while (pSlot)
    {
        if (((SaveFile*)pSlot)->GetType() == 1)
        {
            bFlag1 = true;
        }
        if (((SaveFile*)pSlot)->GetType() == 2)
        {
            bFlag2 = true;
        }
        if (((SaveFile*)pSlot)->GetType() == 3)
        {
            bFlag3 = true;
        }
        pSlot = GetNextSaveFile(&mSaveDevice);
    }

    if (bFlag1 && bFlag2 && bFlag3)
    {
        SetNextState(3);
    }
    else
    {
        SafeLocalizeSPrintf(mMsgStr1, 400, "ifs.loadsave_pc.save02", mXBOXAdditionalFreeNeeded);
        SafeLocalizeStrcpy(mBtnA, "ifs.loadsave_pc.freemoreblocks", 100);
        SafeLocalizeStrcpy(mBtnB, "ifs.loadsave_pc.continue", 100);
        mBtns = 3;
        mBtnDefault = 1;
        mErrorSuccess = true;
        SetNextState(7);
    }
}

void SaveFsm::Update_InitialMemcardCheck_Error()
{
    if (mLoadSavePopupAnswer == -1)
    {
        return;
    }
    ShowLoadSavePopup(false);
    if (mLoadSavePopupAnswer == 1)
    {
        SetNextState(5);
    }
    else if (mErrorSuccess)
    {
        SetNextState(3);
    }
    else
    {
        SetNextState(4);
    }
}

void SaveFsm::Update_PreOp_Error()
{
    if (mLoadSavePopupAnswer == -1)
    {
        return;
    }
    ShowLoadSavePopup(false);
    if (mLoadSavePopupAnswer == 1)
    {
        SetNextState(8);
    }
    else
    {
        SetNextState(4);
    }
}

void SaveFsm::Update_PreOp_ConfirmDashboard()
{
    if (mLoadSavePopupAnswer == -1)
    {
        return;
    }
    ShowLoadSavePopup(false);
    if (!m_preop_UseIMCMsg)
    {
        SafeLocalizeSPrintf(mMsgStr1, 400, "ifs.loadsave_pc.save06", mFailOpStr, mXBOXAdditionalFreeNeeded);
        SafeLocalizeStrcpy(mBtnB, "ifs.loadsave_pc.cancel", 100);
    }
    else
    {
        SafeLocalizeSPrintf(mMsgStr1, 400, "ifs.loadsave_pc.save02", mXBOXAdditionalFreeNeeded);
        SafeLocalizeStrcpy(mBtnB, "ifs.loadsave_pc.continue", 100);
    }
    SafeLocalizeStrcpy(mBtnA, "ifs.loadsave_pc.freemoreblocks", 100);
    mBtns = 3;
    mBtnDefault = 2;
    SetNextState(9);
}

void SaveFsm::Update_PreOp_Filelist()
{
    int iResult = mSaveDevice.CycleRefreshFileList();
    if (iResult == 1)
    {
        return;
    }
    if (iResult)
    {
        SafeLocalizeStrcpy(mMsgStr1, "ifs.loadsave_pc.save09", 400);
        SafeLocalizeStrcpy(mBtnB, "common.ok", 100);
        mBtns = 2;
        mBtnDefault = 2;
        SetNextState(9);
        return;
    }

    unsigned int uiFreeFiles = mSaveDevice.GetFreeFiles();
    unsigned int uiCheckFiles = m_preop_CheckFreeFiles;
    if (uiCheckFiles && uiFreeFiles < uiCheckFiles)
    {
        mXBOXTotalFreeNeeded = uiCheckFiles - uiFreeFiles;
        SafeLocalizeStrcpy(mMsgStr1, "ifs.loadsave_pc.save07", 400);
        SafeLocalizeStrcpy(mBtnB, "common.ok", 100);
        mBtns = 2;
        mBtnDefault = 2;
        SetNextState(9);
        return;
    }

    SetNextState(3);
}

void SaveFsm::Update_PreOp_Format_Prompt()
{
    if (mLoadSavePopupAnswer == -1)
    {
        return;
    }
    ShowLoadSavePopup(false);
    if (mLoadSavePopupAnswer == 1)
    {
        SetNextState(8);
    }
    else if (mLoadSavePopupAnswer == 2)
    {
        SetNextState(4);
    }
    else
    {
        SetNextState(0xD);
    }
}

void SaveFsm::Update_PreOp_Format()
{
    int iResult = mSaveDevice.CycleFormat();
    if (iResult == 1)
    {
        return;
    }
    if (iResult)
    {

        const unsigned short* pJoy = RedLocalizeDB::Find(0x7CF9A572u  , false);
        SafeLocalizeSPrintf(mMsgStr1, 400, "ifs.loadsave_pc.save13", pJoy);
        SafeLocalizeStrcpy(mBtnB, "common.ok", 100);
        mBtns = 2;
        mBtnDefault = 2;
        SetNextState(9);
    }
    else
    {
        SetNextState(8);
    }
}

void SaveFsm::Update_Save_Overwrite()
{
    if (mLoadSavePopupAnswer == -1)
    {
        return;
    }
    ShowLoadSavePopup(false);
    if (mLoadSavePopupAnswer == 1)
    {
        SetNextState(0x11);
    }
    else
    {
        SetNextState(4);
        mLoadQueueCnt = 0;
    }
}

void SaveFsm::Update_Save_Create()
{
    int iResult = mSaveDevice.CycleCreateFile(mLoadFilename[mLoadQueueCnt - 1], mLoadType[mLoadQueueCnt - 1]);
    if (iResult == 1)
    {
        return;
    }
    if (iResult)
    {
        if (iResult == -6)
        {
            SetNextState(22);
        }
        else
        {
            SetNextState(21);
        }
    }
    else
    {
        SetNextState(0x11);
    }
}

void SaveFsm::Update_Save_Open()
{
    int iResult = mSaveDevice.CycleOpenFile(*mCurSaveFile, false);
    if (iResult == 1)
    {
        return;
    }
    if (iResult)
    {
        mSaveErrorAfterClose = true;
        SetNextState(0x14);
    }
    else
    {
        SetNextState(0x12);
    }
}

void SaveFsm::Update_Save_WriteChecksum()
{
    int iResult = mSaveDevice.CycleWriteFile(*mCurSaveFile, &mChecksum, CRC_SIZE);
    if (iResult == 1)
    {
        return;
    }
    if (iResult)
    {
        mSaveErrorAfterClose = true;
        SetNextState(0x14);
    }
    else
    {
        SetNextState(0x13);
    }
}

void SaveFsm::Update_Save_WriteData()
{
    int iResult = mSaveDevice.CycleWriteFile(*mCurSaveFile, mLoadDest[mLoadQueueCnt - 1], mLoadSize[mLoadQueueCnt - 1]);
    if (iResult == 1)
    {
        return;
    }
    if (iResult == 0)
    {
        SetNextState(0x14);
        return;
    }
    mSaveErrorAfterClose = true;
    SetNextState(0x14);
}

void SaveFsm::Update_Save_Close()
{
    int iResult = mSaveDevice.CycleCloseFile(*mCurSaveFile, false);
    if (iResult == 1)
    {
        return;
    }
    if (iResult)
    {
        SetNextState(21);
    }
    else if (mSaveErrorAfterClose == true)
    {
        SetNextState(21);
    }
    else
    {
        ShowLoadSavePopup(false);
        PblUnicode::ustrncnv(mLoadFilename[mLoadQueueCnt - 1], "", 66);
        mLoadDest[mLoadQueueCnt - 1] = 0;
        --mLoadQueueCnt;
        SetNextState(0x1F);
    }
}

void SaveFsm::Update_Save_Error()
{
    if (mLoadSavePopupAnswer == -1)
    {
        return;
    }
    ShowLoadSavePopup(false);
    if (mLoadSavePopupAnswer == 1)
    {
        SetNextState(0xE);
    }
    else
    {
        SetNextState(4);
        mLoadQueueCnt = 0;
    }
}

void SaveFsm::Update_Save_TooManyFiles()
{
    if (mLoadSavePopupAnswer == -1)
    {
        return;
    }
    ShowLoadSavePopup(false);
    if (mLoadSavePopupAnswer == 1)
    {
        SetNextState(4);
    }
    else
    {
        SetNextState(4);
        mLoadQueueCnt = 0;
    }
}

void SaveFsm::Update_Load_Open()
{
    int iResult = mSaveDevice.CycleOpenFile(*mCurSaveFile, false);
    if (iResult == 1)
    {
        return;
    }
    if (iResult)
    {
        SetNextState(28);
    }
    else
    {
        SetNextState(25);
    }
}

void SaveFsm::Update_Load_ReadChecksum()
{
    int iResult = mSaveDevice.CycleReadFile(*mCurSaveFile, &mChecksum, CRC_SIZE);
    if (iResult == 1)
    {
        return;
    }
    if (iResult)
    {
        mLoadErrorAfterClose = true;
        SetNextState(27);
    }
    else
    {
        SetNextState(26);
    }
}

void SaveFsm::Update_Load_ReadData()
{
    int iResult = mSaveDevice.CycleReadFile(*mCurSaveFile, mLoadDest[mLoadQueueCnt - 1], mLoadSize[mLoadQueueCnt - 1]);
    if (iResult == 1)
    {
        return;
    }
    if (iResult)
    {
        mLoadErrorAfterClose = true;
        SetNextState(27);
    }
    else
    {
        PblJournal::Get((PblJournalType)0)->RecordLow(mLoadDest[mLoadQueueCnt - 1], (int)mLoadSize[mLoadQueueCnt - 1]);
        SetNextState(27);
    }
}

void SaveFsm::Update_Load_Close()
{
    int iResult = mSaveDevice.CycleCloseFile(*mCurSaveFile, false);
    if (iResult == 1)
    {
        return;
    }
    if (iResult)
    {
        SetNextState(28);
    }
    else if (mLoadErrorAfterClose == true)
    {
        SetNextState(28);
    }
    else
    {
        ShowLoadSavePopup(false);
        PblUnicode::ustrncnv(mLoadFilename[mLoadQueueCnt - 1], "", 66);
        mLoadDest[mLoadQueueCnt - 1] = 0;
        --mLoadQueueCnt;
        SetNextState(0x1F);
    }
}

void SaveFsm::Update_Load_Error()
{
    if (mLoadSavePopupAnswer == -1)
    {
        return;
    }
    ShowLoadSavePopup(false);
    SetNextState(4);
    mLoadQueueCnt = 0;
}

void SaveFsm::Update_Delete()
{
    int iResult = mSaveDevice.CycleDeleteFile(mLoadFilename[mLoadQueueCnt - 1], mLoadType[mLoadQueueCnt - 1]);
    if (iResult == 1)
    {
        return;
    }
    if (iResult)
    {
        SetNextState(30);
    }
    else
    {
        ShowLoadSavePopup(false);
        PblUnicode::ustrncnv(mLoadFilename[mLoadQueueCnt - 1], "", 66);
        mLoadDest[mLoadQueueCnt - 1] = 0;
        --mLoadQueueCnt;
        SetNextState(0x1F);
    }
}

void SaveFsm::Update_Delete_Error()
{
    if (mLoadSavePopupAnswer == -1)
    {
        return;
    }
    ShowLoadSavePopup(false);
    SetNextState(4);
    mLoadQueueCnt = 0;
}

void SaveFsm::ShowLoadSavePopup(bool bSetup)
{

    RedInterfaceElement* pTitle = RedInterfaceElement::Find(0x9E227C3Fu  );
    RedInterfaceElement* pBtnA = RedInterfaceElement::Find(0x4DB5F949u  );
    RedInterfaceElement* pBtnB = RedInterfaceElement::Find(0x597FBABCu  );
    RedInterfaceElement* pBtnC = RedInterfaceElement::Find(0x3C76CD7Bu  );

    if (bSetup)
    {
        ((RedTextElement*)pBtnA)->SetText((unsigned short const*)mBtnA, true);
        ((RedTextElement*)pBtnB)->SetText((unsigned short const*)mBtnB, true);
        ((RedTextElement*)pBtnC)->SetText((unsigned short const*)mBtnC, true);
        pTitle->Enable(true);
        pBtnA->Enable((mBtns & 1) != 0);
        pBtnB->Enable((mBtns >> 1 & 1) != 0);
        pBtnC->Enable((mBtns >> 2 & 1) != 0);
    }

    LuaHelper::CallGlobalProc("Popup_LoadSave2_ResizeButtons");
    LuaHelper::CallGlobalProc("Popup_LoadSave2_SelectButton", (float)mBtnDefault);
    RedInterfaceElement* pPopup = RedInterfaceElement::Find(0xE65C8183u  );
    pPopup->Enable(bSetup);
    LuaHelper::CallGlobalProc("gPopup_Loadsave2_fnSetTitleStr", mMsgStr1);
}

unsigned short* SafeLocalizeStrcpy(unsigned short* pusDest, const char* pcSrc, unsigned int uiSize)
{
    const unsigned short* pusText = RedLocalizeDB::Find(PblHash(pcSrc), false);
    if (!pusText)
    {
        PblUnicode::ustrncnv(pusDest, pcSrc, uiSize);
        return 0;
    }
    wcscpy((wchar_t*)pusDest, (const wchar_t*)pusText);
    return pusDest;
}

bool SaveFsm::GetSuccess() const
{
    return mCurState == 3;
}

void* GetNextSaveFile(void* pDevice)
{
    return ((SaveDevice*)pDevice)->GetNextFile();
}

void sub_631640()
{
}
