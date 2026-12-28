#include "pcRedDeviceEnumerator.h"

namespace pcRedDeviceEnumerator
{

unsigned int AppMinFullscreenWidth = 640;

unsigned int AppMinFullscreenHeight = 480;

unsigned int AppMinColorChannelBits = 5;

unsigned int AppMinAlphaChannelBits = 1;

unsigned int AppMinDepthBits = 15;

unsigned int AppMinStencilBits = 1;

bool AppUsesDepthBuffer = true;

PblList<D3DAdapterInfo> m_AdapterInfoList;

bool AppUsesMixedVP = false;

bool AppRequiresWindowed = false;

bool AppRequiresFullscreen = false;

bool (*ConfirmDeviceCallback)(D3DCAPS9* pCaps, VertexProcessingType vpType,
                              D3DFORMAT backBufferFormat) = 0;

IDirect3D9* m_pD3D = 0;

}

unsigned int ColorChannelBits(D3DFORMAT fmt)
{
    switch (fmt)
    {
    case D3DFMT_R8G8B8:
        return 8;
    case D3DFMT_A8R8G8B8:
        return 8;
    case D3DFMT_X8R8G8B8:
        return 8;
    case D3DFMT_R5G6B5:
        return 5;
    case D3DFMT_X1R5G5B5:
        return 5;
    case D3DFMT_A1R5G5B5:
        return 5;
    case D3DFMT_A4R4G4B4:
        return 4;
    case D3DFMT_R3G3B2:
        return 2;
    case D3DFMT_A8R3G3B2:
        return 2;
    case D3DFMT_X4R4G4B4:
        return 4;
    case D3DFMT_A2B10G10R10:
        return 10;
    case D3DFMT_A2R10G10B10:
        return 10;
    default:
        return 0;
    }
}

unsigned int AlphaChannelBits(D3DFORMAT fmt)
{
    switch (fmt)
    {
    case D3DFMT_R8G8B8:
        return 0;
    case D3DFMT_A8R8G8B8:
        return 8;
    case D3DFMT_X8R8G8B8:
        return 0;
    case D3DFMT_R5G6B5:
        return 0;
    case D3DFMT_X1R5G5B5:
        return 0;
    case D3DFMT_A1R5G5B5:
        return 1;
    case D3DFMT_A4R4G4B4:
        return 4;
    case D3DFMT_R3G3B2:
        return 0;
    case D3DFMT_A8R3G3B2:
        return 8;
    case D3DFMT_X4R4G4B4:
        return 0;
    case D3DFMT_A2B10G10R10:
        return 2;
    case D3DFMT_A2R10G10B10:
        return 2;
    default:
        return 0;
    }
}

unsigned int DepthBits(D3DFORMAT fmt)
{
    switch (fmt)
    {
    case D3DFMT_D16:
        return 16;
    case D3DFMT_D15S1:
        return 15;
    case D3DFMT_D24X8:
        return 24;
    case D3DFMT_D24S8:
        return 24;
    case D3DFMT_D24X4S4:
        return 24;
    case D3DFMT_D32:
        return 32;
    default:
        return 0;
    }
}

unsigned int StencilBits(D3DFORMAT fmt)
{
    switch (fmt)
    {
    case D3DFMT_D16:
        return 0;
    case D3DFMT_D15S1:
        return 1;
    case D3DFMT_D24X8:
        return 0;
    case D3DFMT_D24S8:
        return 8;
    case D3DFMT_D24X4S4:
        return 4;
    case D3DFMT_D32:
        return 0;
    default:
        return 0;
    }
}

D3DDeviceCombo::D3DDeviceCombo()
{
}

D3DDeviceCombo::~D3DDeviceCombo()
{
    while (DepthStencilFormatList.GetCount() > 0)
    {
        PblList<D3DFormat>::Node* pNode = DepthStencilFormatList.GetFirst();
        D3DFormat* pFormat = pNode->_pObject;
        DepthStencilFormatList.Remove(pNode);
        delete pFormat;
    }
    while (TextureFormatList.GetCount() > 0)
    {
        PblList<D3DFormat>::Node* pNode = TextureFormatList.GetFirst();
        D3DFormat* pFormat = pNode->_pObject;
        TextureFormatList.Remove(pNode);
        delete pFormat;
    }
    while (MultiSampleTypeList.GetCount() > 0)
    {
        PblList<D3DMultisampleType>::Node* pNode = MultiSampleTypeList.GetFirst();
        D3DMultisampleType* pType = pNode->_pObject;
        MultiSampleTypeList.Remove(pNode);
        delete pType;
    }
    while (MultiSampleQualityList.GetCount() > 0)
    {
        PblList<D3DMultisampleQuality>::Node* pNode = MultiSampleQualityList.GetFirst();
        D3DMultisampleQuality* pQuality = pNode->_pObject;
        MultiSampleQualityList.Remove(pNode);
        delete pQuality;
    }
    while (DSMSConflictList.GetCount() > 0)
    {
        PblList<D3DDSMSConflict>::Node* pNode = DSMSConflictList.GetFirst();
        D3DDSMSConflict* pConflict = pNode->_pObject;
        DSMSConflictList.Remove(pNode);
        delete pConflict;
    }
    while (VertexProcessingTypeList.GetCount() > 0)
    {
        PblList<D3DVertexProcessingType>::Node* pNode = VertexProcessingTypeList.GetFirst();
        D3DVertexProcessingType* pType = pNode->_pObject;
        VertexProcessingTypeList.Remove(pNode);
        delete pType;
    }
    while (PresentIntervalList.GetCount() > 0)
    {
        PblList<D3DPresentInterval>::Node* pNode = PresentIntervalList.GetFirst();
        D3DPresentInterval* pInterval = pNode->_pObject;
        PresentIntervalList.Remove(pNode);
        delete pInterval;
    }
}

D3DDeviceInfo::~D3DDeviceInfo()
{
    while (DeviceComboList.GetCount() > 0)
    {
        PblList<D3DDeviceCombo>::Node* pNode = DeviceComboList.GetFirst();
        D3DDeviceCombo* pDeviceCombo = pNode->_pObject;
        DeviceComboList.Remove(pNode);
        delete pDeviceCombo;
    }
}

D3DAdapterInfo::~D3DAdapterInfo()
{
    while (DisplayModeList.GetCount() > 0)
    {
        PblList<D3DDisplayMode>::Node* pNode = DisplayModeList.GetFirst();
        D3DDisplayMode* pDisplayMode = pNode->_pObject;
        DisplayModeList.Remove(pNode);
        delete pDisplayMode;
    }
    while (DeviceInfoList.GetCount() > 0)
    {
        PblList<D3DDeviceInfo>::Node* pNode = DeviceInfoList.GetFirst();
        D3DDeviceInfo* pDeviceInfo = pNode->_pObject;
        DeviceInfoList.Remove(pNode);
        delete pDeviceInfo;
    }
}

namespace pcRedDeviceEnumerator
{

void BuildTextureFormatList(D3DDeviceCombo* pDeviceCombo)
{
    D3DFORMAT afmtTextureFormats[28];
    afmtTextureFormats[0] = D3DFMT_R3G3B2;
    afmtTextureFormats[1] = D3DFMT_L8;
    afmtTextureFormats[2] = D3DFMT_A8;
    afmtTextureFormats[3] = D3DFMT_A4L4;
    afmtTextureFormats[4] = D3DFMT_P8;
    afmtTextureFormats[5] = D3DFMT_R5G6B5;
    afmtTextureFormats[6] = D3DFMT_X1R5G5B5;
    afmtTextureFormats[7] = D3DFMT_X4R4G4B4;
    afmtTextureFormats[8] = D3DFMT_A1R5G5B5;
    afmtTextureFormats[9] = D3DFMT_A4R4G4B4;
    afmtTextureFormats[10] = D3DFMT_A8R3G3B2;
    afmtTextureFormats[11] = D3DFMT_L16;
    afmtTextureFormats[12] = D3DFMT_A8L8;
    afmtTextureFormats[13] = D3DFMT_A8P8;
    afmtTextureFormats[14] = D3DFMT_R8G8B8;
    afmtTextureFormats[15] = D3DFMT_X8R8G8B8;
    afmtTextureFormats[16] = D3DFMT_X8B8G8R8;
    afmtTextureFormats[17] = D3DFMT_G16R16;
    afmtTextureFormats[18] = D3DFMT_A8R8G8B8;
    afmtTextureFormats[19] = D3DFMT_A8B8G8R8;
    afmtTextureFormats[20] = D3DFMT_A2R10G10B10;
    afmtTextureFormats[21] = D3DFMT_A2B10G10R10;
    afmtTextureFormats[22] = D3DFMT_DXT1;
    afmtTextureFormats[23] = D3DFMT_DXT2;
    afmtTextureFormats[24] = D3DFMT_DXT3;
    afmtTextureFormats[25] = D3DFMT_DXT4;
    afmtTextureFormats[26] = D3DFMT_DXT5;
    afmtTextureFormats[27] = D3DFMT_A16B16G16R16;

    for (unsigned int ifmt = 0; ifmt < 28; ++ifmt)
    {
        const D3DFORMAT fmt = afmtTextureFormats[ifmt];

        if (FAILED(m_pD3D->CheckDeviceFormat(pDeviceCombo->AdapterOrdinal,
                                             pDeviceCombo->DevType,
                                             pDeviceCombo->AdapterFormat,
                                             0, D3DRTYPE_TEXTURE, fmt)))
        {
            continue;
        }

        D3DFormat* pTextureFormat = new D3DFormat;
        pTextureFormat->format = fmt;
        pDeviceCombo->TextureFormatList.AddLast(&pTextureFormat->mNode, pTextureFormat);
    }
}

void BuildDepthStencilFormatList(D3DDeviceCombo* pDeviceCombo)
{
    D3DFORMAT afmtDepthStencilFormats[6];
    afmtDepthStencilFormats[0] = D3DFMT_D16;
    afmtDepthStencilFormats[1] = D3DFMT_D15S1;
    afmtDepthStencilFormats[2] = D3DFMT_D24X8;
    afmtDepthStencilFormats[3] = D3DFMT_D24S8;
    afmtDepthStencilFormats[4] = D3DFMT_D24X4S4;
    afmtDepthStencilFormats[5] = D3DFMT_D32;

    for (unsigned int ifmt = 0; ifmt < 6; ++ifmt)
    {
        const D3DFORMAT fmt = afmtDepthStencilFormats[ifmt];

        if (DepthBits(fmt) < AppMinDepthBits)
        {
            continue;
        }
        if (StencilBits(fmt) < AppMinStencilBits)
        {
            continue;
        }

        if (FAILED(m_pD3D->CheckDeviceFormat(pDeviceCombo->AdapterOrdinal,
                                             pDeviceCombo->DevType,
                                             pDeviceCombo->AdapterFormat,
                                             D3DUSAGE_DEPTHSTENCIL, D3DRTYPE_SURFACE, fmt)))
        {
            continue;
        }
        if (FAILED(m_pD3D->CheckDepthStencilMatch(pDeviceCombo->AdapterOrdinal,
                                                  pDeviceCombo->DevType,
                                                  pDeviceCombo->AdapterFormat,
                                                  pDeviceCombo->BackBufferFormat, fmt)))
        {
            continue;
        }

        D3DFormat* pDepthStencilFormat = new D3DFormat;
        pDepthStencilFormat->format = fmt;
        pDeviceCombo->DepthStencilFormatList.AddLast(&pDepthStencilFormat->mNode,
                                                     pDepthStencilFormat);
    }
}

void BuildMultiSampleTypeList(D3DDeviceCombo* pDeviceCombo)
{
    D3DMULTISAMPLE_TYPE amsTypeArray[D3DMULTISAMPLE_16_SAMPLES + 1];
    for (int i = 0; i < D3DMULTISAMPLE_16_SAMPLES + 1; ++i)
    {
        amsTypeArray[i] = (D3DMULTISAMPLE_TYPE)i;
    }

    for (unsigned int ims = 0; ims < D3DMULTISAMPLE_16_SAMPLES + 1; ++ims)
    {
        const D3DMULTISAMPLE_TYPE msType = amsTypeArray[ims];
        DWORD dwMSQuality;

        if (FAILED(m_pD3D->CheckDeviceMultiSampleType(pDeviceCombo->AdapterOrdinal,
                                                      pDeviceCombo->DevType,
                                                      pDeviceCombo->BackBufferFormat,
                                                      pDeviceCombo->IsWindowed,
                                                      msType, &dwMSQuality)))
        {
            continue;
        }

        D3DMultisampleType* pMultiSampleType = new D3DMultisampleType;
        pMultiSampleType->MSType = msType;
        D3DMultisampleQuality* pMultiSampleQuality = new D3DMultisampleQuality;
        pMultiSampleQuality->MSQuality = dwMSQuality;

        pDeviceCombo->MultiSampleTypeList.AddLast(&pMultiSampleType->mNode, pMultiSampleType);
        pDeviceCombo->MultiSampleQualityList.AddLast(&pMultiSampleQuality->mNode,
                                                     pMultiSampleQuality);
    }
}

void BuildDSMSConflictList(D3DDeviceCombo* pDeviceCombo)
{
    for (PblList<D3DFormat>::Itor idsf = pDeviceCombo->DepthStencilFormatList.Begin();
         idsf != pDeviceCombo->DepthStencilFormatList.End(); ++idsf)
    {
        const D3DFORMAT dsFmt = idsf->format;

        for (PblList<D3DMultisampleType>::Itor ims = pDeviceCombo->MultiSampleTypeList.Begin();
             ims != pDeviceCombo->MultiSampleTypeList.End(); ++ims)
        {
            const D3DMULTISAMPLE_TYPE msType = ims->MSType;

            if (SUCCEEDED(m_pD3D->CheckDeviceMultiSampleType(pDeviceCombo->AdapterOrdinal,
                                                             pDeviceCombo->DevType,
                                                             dsFmt,
                                                             pDeviceCombo->IsWindowed,
                                                             msType, 0)))
            {
                continue;
            }

            D3DDSMSConflict* pDSMSConflict = new D3DDSMSConflict;
            pDSMSConflict->DSFormat = dsFmt;
            pDSMSConflict->MSType = msType;
            pDeviceCombo->DSMSConflictList.Add(&pDSMSConflict->mNode, pDSMSConflict);
        }
    }
}

void BuildPresentIntervalList(D3DDeviceInfo* pDeviceInfo, D3DDeviceCombo* pDeviceCombo)
{
    UINT auiPresentIntervals[6];
    auiPresentIntervals[0] = D3DPRESENT_INTERVAL_IMMEDIATE;
    auiPresentIntervals[1] = D3DPRESENT_INTERVAL_DEFAULT;
    auiPresentIntervals[2] = D3DPRESENT_INTERVAL_ONE;
    auiPresentIntervals[3] = D3DPRESENT_INTERVAL_TWO;
    auiPresentIntervals[4] = D3DPRESENT_INTERVAL_THREE;
    auiPresentIntervals[5] = D3DPRESENT_INTERVAL_FOUR;

    for (unsigned int i = 0; i < 6; ++i)
    {
        const UINT uiInterval = auiPresentIntervals[i];

        if (pDeviceCombo->IsWindowed)
        {
            if (uiInterval == D3DPRESENT_INTERVAL_TWO ||
                uiInterval == D3DPRESENT_INTERVAL_THREE ||
                uiInterval == D3DPRESENT_INTERVAL_FOUR)
            {
                continue;
            }
        }

        if (uiInterval != D3DPRESENT_INTERVAL_DEFAULT &&
            !(pDeviceInfo->Caps.PresentationIntervals & uiInterval))
        {
            continue;
        }

        D3DPresentInterval* pPresentInterval = new D3DPresentInterval;
        pPresentInterval->presentInterval = uiInterval;
        pDeviceCombo->PresentIntervalList.AddLast(&pPresentInterval->mNode, pPresentInterval);
    }
}

void BuildVertexProcessingTypeList(D3DDeviceInfo* pDeviceInfo, D3DDeviceCombo* pDeviceCombo)
{
    if (pDeviceInfo->Caps.DevCaps & D3DDEVCAPS_HWTRANSFORMANDLIGHT)
    {
        if (pDeviceInfo->Caps.DevCaps & D3DDEVCAPS_PUREDEVICE)
        {
            if (ConfirmDeviceCallback == 0 ||
                ConfirmDeviceCallback(&pDeviceInfo->Caps, PURE_HARDWARE_VP,
                                      pDeviceCombo->BackBufferFormat))
            {
                D3DVertexProcessingType* pVertexProcessingType = new D3DVertexProcessingType;
                pVertexProcessingType->vpType = PURE_HARDWARE_VP;
                pDeviceCombo->VertexProcessingTypeList.AddLast(&pVertexProcessingType->mNode,
                                                               pVertexProcessingType);
            }
        }

        if (ConfirmDeviceCallback == 0 ||
            ConfirmDeviceCallback(&pDeviceInfo->Caps, HARDWARE_VP,
                                  pDeviceCombo->BackBufferFormat))
        {
            D3DVertexProcessingType* pVertexProcessingType = new D3DVertexProcessingType;
            pVertexProcessingType->vpType = HARDWARE_VP;
            pDeviceCombo->VertexProcessingTypeList.AddLast(&pVertexProcessingType->mNode,
                                                           pVertexProcessingType);
        }

        if (AppUsesMixedVP)
        {
            if (ConfirmDeviceCallback == 0 ||
                ConfirmDeviceCallback(&pDeviceInfo->Caps, MIXED_VP,
                                      pDeviceCombo->BackBufferFormat))
            {
                D3DVertexProcessingType* pVertexProcessingType = new D3DVertexProcessingType;
                pVertexProcessingType->vpType = MIXED_VP;
                pDeviceCombo->VertexProcessingTypeList.AddLast(&pVertexProcessingType->mNode,
                                                               pVertexProcessingType);
            }
        }
    }

    if (ConfirmDeviceCallback == 0 ||
        ConfirmDeviceCallback(&pDeviceInfo->Caps, SOFTWARE_VP,
                              pDeviceCombo->BackBufferFormat))
    {
        D3DVertexProcessingType* pVertexProcessingType = new D3DVertexProcessingType;
        pVertexProcessingType->vpType = SOFTWARE_VP;
        pDeviceCombo->VertexProcessingTypeList.AddLast(&pVertexProcessingType->mNode,
                                                       pVertexProcessingType);
    }
}

void EnumerateDeviceCombos(D3DDeviceInfo* pDeviceInfo, PblList<D3DFormat>* pAdapterFormatList)
{
    const D3DFORMAT afmtBackBufferFormats[6] = {
        D3DFMT_A8R8G8B8, D3DFMT_X8R8G8B8, D3DFMT_A2R10G10B10,
        D3DFMT_R5G6B5, D3DFMT_A1R5G5B5, D3DFMT_X1R5G5B5
    };

    bool abWindowed[2];
    abWindowed[0] = false;
    abWindowed[1] = true;

    for (PblList<D3DFormat>::Itor iaf = pAdapterFormatList->Begin();
         iaf != pAdapterFormatList->End(); ++iaf)
    {
        const D3DFORMAT adapterFormat = iaf->format;

        for (unsigned int ifmt = 0; ifmt < 6; ++ifmt)
        {
            const D3DFORMAT backBufferFormat = afmtBackBufferFormats[ifmt];

            if (AlphaChannelBits(backBufferFormat) < AppMinAlphaChannelBits)
            {
                continue;
            }

            for (unsigned int iwindowed = 0; iwindowed < 2; ++iwindowed)
            {
                const bool bWindowed = abWindowed[iwindowed];

                if (!bWindowed && AppRequiresWindowed)
                {
                    continue;
                }
                if (bWindowed && AppRequiresFullscreen)
                {
                    continue;
                }

                if (FAILED(m_pD3D->CheckDeviceType(pDeviceInfo->AdapterOrdinal,
                                                   pDeviceInfo->DevType,
                                                   adapterFormat, backBufferFormat,
                                                   bWindowed)))
                {
                    continue;
                }

                D3DDeviceCombo* pDeviceCombo = new D3DDeviceCombo;
                if (pDeviceCombo == 0)
                {
                    return;
                }

                pDeviceCombo->AdapterOrdinal = pDeviceInfo->AdapterOrdinal;
                pDeviceCombo->DevType = pDeviceInfo->DevType;
                pDeviceCombo->AdapterFormat = adapterFormat;
                pDeviceCombo->BackBufferFormat = backBufferFormat;
                pDeviceCombo->IsWindowed = bWindowed;

                BuildTextureFormatList(pDeviceCombo);

                if (AppUsesDepthBuffer)
                {
                    BuildDepthStencilFormatList(pDeviceCombo);
                    if (pDeviceCombo->DepthStencilFormatList.GetCount() == 0)
                    {
                        delete pDeviceCombo;
                        continue;
                    }
                }

                BuildMultiSampleTypeList(pDeviceCombo);
                if (pDeviceCombo->MultiSampleTypeList.GetCount() == 0)
                {
                    delete pDeviceCombo;
                    continue;
                }

                BuildDSMSConflictList(pDeviceCombo);
                BuildVertexProcessingTypeList(pDeviceInfo, pDeviceCombo);
                if (pDeviceCombo->VertexProcessingTypeList.GetCount() == 0)
                {
                    delete pDeviceCombo;
                    continue;
                }

                BuildPresentIntervalList(pDeviceInfo, pDeviceCombo);
                pDeviceInfo->DeviceComboList.Add(&pDeviceCombo->mNode, pDeviceCombo);
            }
        }
    }
}

void EnumerateDevices(D3DAdapterInfo* pAdapterInfo, PblList<D3DFormat>* pAdapterFormatList)
{
    D3DDEVTYPE adevTypeArray[1];
    adevTypeArray[0] = D3DDEVTYPE_HAL;
    const unsigned int uiDevTypeArrayCount = sizeof(adevTypeArray) / sizeof(adevTypeArray[0]);

    for (unsigned int iDeviceType = 0; iDeviceType < uiDevTypeArrayCount; ++iDeviceType)
    {
        D3DDeviceInfo* pDeviceInfo = new D3DDeviceInfo;

        if (pDeviceInfo == 0)
        {
            return;
        }

        pDeviceInfo->AdapterOrdinal = pAdapterInfo->AdapterOrdinal;
        pDeviceInfo->DevType = adevTypeArray[iDeviceType];

        if (FAILED(m_pD3D->GetDeviceCaps(pAdapterInfo->AdapterOrdinal, pDeviceInfo->DevType,
                                         &pDeviceInfo->Caps)))
        {
            delete pDeviceInfo;
            continue;
        }

        EnumerateDeviceCombos(pDeviceInfo, pAdapterFormatList);
        if (pDeviceInfo->DeviceComboList.GetCount() == 0)
        {
            delete pDeviceInfo;
            continue;
        }

        pAdapterInfo->DeviceInfoList.AddLast(&pDeviceInfo->mNode, pDeviceInfo);
    }
}

void Enumerate(unsigned int uiMinColorChannelBits, unsigned int uiMinAlphaChannelBits,
               unsigned int uiMinDepthBits, unsigned int uiMinStencilBits)
{
    PblList<D3DFormat> adapterFormatList;

    AppMinColorChannelBits = uiMinColorChannelBits;
    AppMinAlphaChannelBits = uiMinAlphaChannelBits;
    AppMinDepthBits = uiMinDepthBits;
    AppMinStencilBits = uiMinStencilBits;

    const UINT uiNumAdapters = m_pD3D->GetAdapterCount();
    for (UINT uiAdapter = 0; uiAdapter < uiNumAdapters; ++uiAdapter)
    {
        D3DAdapterInfo* pAdapterInfo = new D3DAdapterInfo;
        pAdapterInfo->AdapterOrdinal = uiAdapter;
        m_pD3D->GetAdapterIdentifier(uiAdapter, 0, &pAdapterInfo->AdapterIdentifier);

        adapterFormatList.Clear();

        const UINT uiNumAdapterModes =
            m_pD3D->GetAdapterModeCount(uiAdapter, D3DFMT_X8R8G8B8);
        for (UINT uiMode = 0; uiMode < uiNumAdapterModes; ++uiMode)
        {
            D3DDISPLAYMODE displayMode;
            m_pD3D->EnumAdapterModes(uiAdapter, D3DFMT_X8R8G8B8, uiMode, &displayMode);

            if (displayMode.Width < AppMinFullscreenWidth)
            {
                continue;
            }
            if (displayMode.Height < AppMinFullscreenHeight)
            {
                continue;
            }
            if (ColorChannelBits(displayMode.Format) < AppMinColorChannelBits)
            {
                continue;
            }

            D3DDisplayMode* pDisplayMode = new D3DDisplayMode;
            pDisplayMode->displayMode = displayMode;

            for (PblList<D3DDisplayMode>::Node* pAt = pAdapterInfo->DisplayModeList.GetFirst();
                 pAt->_pObject != pAdapterInfo->DisplayModeList._head._pObject;
                 pAt = pAt->_pNext)
            {
                const D3DDISPLAYMODE& mode = pAt->_pObject->displayMode;
                if (mode.Width != pDisplayMode->displayMode.Width)
                {
                    if (mode.Width > pDisplayMode->displayMode.Width)
                    {
                        pAdapterInfo->DisplayModeList.AddBefore(pAt, &pDisplayMode->mNode, pDisplayMode);
                        break;
                    }
                    continue;
                }
                if (mode.Height != pDisplayMode->displayMode.Height)
                {
                    if (mode.Height > pDisplayMode->displayMode.Height)
                    {
                        pAdapterInfo->DisplayModeList.AddBefore(pAt, &pDisplayMode->mNode, pDisplayMode);
                        break;
                    }
                    continue;
                }
                if (mode.RefreshRate >= pDisplayMode->displayMode.RefreshRate)
                {
                    pAdapterInfo->DisplayModeList.AddBefore(pAt, &pDisplayMode->mNode, pDisplayMode);
                    break;
                }
            }
            if (pDisplayMode->mNode._pList == 0)
            {
                pAdapterInfo->DisplayModeList.Add(&pDisplayMode->mNode, pDisplayMode);
            }

            bool bFound = false;
            for (PblList<D3DFormat>::Itor it = adapterFormatList.Begin();
                 it != adapterFormatList.End(); ++it)
            {
                if (it->format == pDisplayMode->displayMode.Format)
                {
                    bFound = true;
                    break;
                }
            }
            if (!bFound)
            {
                D3DFormat* pAdapterFormat = new D3DFormat;
                pAdapterFormat->format = displayMode.Format;
                adapterFormatList.Add(&pAdapterFormat->mNode, pAdapterFormat);
            }
        }

        EnumerateDevices(pAdapterInfo, &adapterFormatList);

        if (pAdapterInfo->DeviceInfoList.GetCount() == 0)
        {
            delete pAdapterInfo;
        }
        else
        {
            m_AdapterInfoList.Add(&pAdapterInfo->mNode, pAdapterInfo);
        }
    }

    while (adapterFormatList.GetCount() > 0)
    {
        PblList<D3DFormat>::Node* pNode = adapterFormatList.GetFirst();
        D3DFormat* pFormat = pNode->_pObject;
        adapterFormatList.Remove(pNode);
        delete pFormat;
    }
}

PblList<D3DAdapterInfo>& GetDeviceList()
{
    return m_AdapterInfoList;
}

void Init(IDirect3D9* pD3D)
{
    m_pD3D = pD3D;
}
}
