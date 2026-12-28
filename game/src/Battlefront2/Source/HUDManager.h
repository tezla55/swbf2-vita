#pragma once

#include <stddef.h>

#include <stddef.h>

#include "CameraManager.h"
#include "HUDItem.h"

class RedScreenGroupElement;

class PblFileChunk;

namespace HUD
{

class Editor;

namespace Manager
{

class ConfigFile : public HUD::Item
{
public:

    ConfigFile(const char* const pName, Factory::ItemCallback pCallback, void* const pUserData)
        : HUD::Item(pName, pCallback, pUserData)
    {
        mWidescreen = false;
        mWidescreenSet = false;
        mNumSupportedViewPorts = 0;
        mNumSupportedSplitModes = 0;
    }

    virtual bool SetProperty(const unsigned int uHashID, const void* pValue);
    virtual bool GetProperty(const unsigned int uHashID, void* pValue);
    virtual const char* PropertyTranslateEnum(const unsigned int uHashID, const unsigned int uValue);

protected:
    virtual void PostReadSetup();
    virtual void WriteData(HUD::File& file, unsigned int uTabs);

    bool ReadData(PblConfig& config, PblConfig::Data& data);

public:
    unsigned int mNumSupportedViewPorts;
    unsigned int mSupportedViewPorts[4];
    unsigned int mNumSupportedSplitModes;
    unsigned int mSupportedSplitModes[2];
    bool mWidescreen : 1;
    bool mWidescreenSet : 1;

    bool SplitSupported() const
    {
        for (unsigned int i = 0; i < mNumSupportedSplitModes; ++i)
        {
            switch (mSupportedSplitModes[i])
            {
            case 0:
                break;
            case 1:
                return true;
            }
        }
        return mNumSupportedSplitModes == 0;
    }

    bool ViewportsSupported() const
    {
        for (unsigned int i = 0; i < mNumSupportedViewPorts; ++i)
        {
            if (mSupportedViewPorts[i] == CameraManager::Instance()->GetNumCameras())
            {
                return true;
            }
        }
        return mNumSupportedViewPorts == 0;
    }

    bool Widescreen() const { return !mWidescreenSet || mWidescreen; }

    class Factory : public HUD::Item::Factory
    {
    public:
        Factory() : HUD::Item::Factory(0xD4E0C797u  )
        {
            mName = "FileInfo";
        }

        virtual HUD::Item* CreateItem(const char* const pName, ItemCallback pCallback,
                                      void* const pUserData);
    };
};

void Open();

void Close();

bool Write();

void Load(PblFileChunk& chunk);

}

extern Manager::ConfigFile* gConfigFiles[256];

extern int gEditHeap;
extern RedScreenGroupElement* gScreenGroup;
extern RedScreenGroupElement* gScreenGroupEdit;
extern bool gScreenGroupEditEnabled;

}

extern HUD::Editor* gEditor;
