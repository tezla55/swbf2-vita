#include "pcRedTexture.h"

#include <d3dx9.h>
#include <string.h>

#include "PebbleFL/Common/PblChunk.h"
#include "PebbleFL/Common/PblFile.h"
#include "PebbleFL/Common/PblUnicode.h"
#include "RedEngineFL/Util/RedLocalizeDB.h"

extern "C" {
void R0TexRegName(unsigned h, const char* n);
void R0TexBindName(void* tex, unsigned h);
}

PblHashTable<RedTexture, 4096> RedTexture::s_textureHashTable;

unsigned int RedTexture::s_uiGeneration = 1;
extern "C" unsigned g_r0TexHit = 0, g_r0TexMiss = 0;

#ifdef VITA
extern "C" int g_r0ItemFast;
#define R0_ITEMFAST() g_r0ItemFast
#else
#define R0_ITEMFAST() 0
#endif

#ifdef VITA

extern "C" int g_r0ConUi;
extern "C" unsigned char* R0ConUiLoad(const char* pcName, int* piW, int* piH);
static const char* const s_r0ConUiNames[] = {
    "bf2_buttons_botleft", "bf2_buttons_botright", "bf2_buttons_items_center",
    "bf2_buttons_midleft", "bf2_buttons_midright", "bf2_buttons_title_center",
    "bf2_buttons_topleft", "bf2_buttons_topright", "bf2_buttons_upleft",
    "bf2_buttons_upright", "border_3_pieces",

    "headerbuttonleft", "headerbuttonmid", "headerbuttonright",
    "headerbuttonleft_highlighted", "headerbuttonmid_highlighted", "headerbuttonright_highlighted",
    "BF2_basicbutton_left", "BF2_basicbutton_mid", "BF2_basicbutton_right",
    "border_dropdown",
    "btna", "btnb", "btnmisc", "btnmisc2",
};
static const char* const s_r0ConUiFiles[] = {
    "bf2_buttons_botleft", "bf2_buttons_botright", "bf2_buttons_items_center",
    "bf2_buttons_midleft", "bf2_buttons_midright", "bf2_buttons_title_center",
    "bf2_buttons_topleft", "bf2_buttons_topright", "bf2_buttons_upleft",
    "bf2_buttons_upright", "border_3_pieces",
    "bf2_buttons_topleft", "bf2_buttons_title_center", "bf2_buttons_topright",
    "bf2_buttons_upleft", "bf2_buttons_items_center", "bf2_buttons_upright",
    "bf2_buttons_midleft", "bf2_buttons_items_center", "bf2_buttons_midright",
    "border_3_pieces",
    "btna", "btnb", "btnmisc", "btnmisc2",
};
enum { R0CONUI_N = sizeof(s_r0ConUiNames) / sizeof(s_r0ConUiNames[0]) };
static unsigned int s_r0ConUiHash[R0CONUI_N];
static unsigned char* s_r0ConUiPx[R0CONUI_N];
static int s_r0ConUiW[R0CONUI_N], s_r0ConUiH[R0CONUI_N];
static unsigned char s_r0ConUiTried[R0CONUI_N];
static bool s_r0ConUiInit = false;

static void R0ConUiSwap(RedTexture* pTex, unsigned int uiHash)
{
    if (!g_r0ConUi || !uiHash || pTex->m_type != RedTexture::PC_REDTEXTURE_TYPE_TEXTURE)
    {
        return;
    }
    if (!s_r0ConUiInit)
    {
        for (int i = 0; i < R0CONUI_N; ++i)
        {
            s_r0ConUiHash[i] = PblHash(s_r0ConUiNames[i]);
        }
        s_r0ConUiInit = true;
    }
    for (int i = 0; i < R0CONUI_N; ++i)
    {
        if (s_r0ConUiHash[i] != uiHash)
        {
            continue;
        }
        if (!s_r0ConUiTried[i])
        {
            s_r0ConUiTried[i] = 1;
            s_r0ConUiPx[i] = R0ConUiLoad(s_r0ConUiFiles[i], &s_r0ConUiW[i], &s_r0ConUiH[i]);
        }
        const int w = s_r0ConUiW[i], h = s_r0ConUiH[i];
        if (!s_r0ConUiPx[i])
        {
            return;
        }
        IDirect3DTexture9* pNew = 0;
        if (RedRenderer::pcGetDevice()->CreateTexture(w, h, 1, 0, D3DFMT_A8R8G8B8, D3DPOOL_MANAGED, &pNew, 0) != D3D_OK || !pNew)
        {
            return;
        }
        D3DLOCKED_RECT lr;
        if (pNew->LockRect(0, &lr, 0, 0) == D3D_OK)
        {
            for (int y = 0; y < h; ++y)
            {
                memcpy((unsigned char*)lr.pBits + y * lr.Pitch, s_r0ConUiPx[i] + y * w * 4, w * 4);
            }
            pNew->UnlockRect(0);
        }
        if (pTex->m_pTexture)
        {
            pTex->m_pTexture->Release();
        }
        pTex->m_pTexture = pNew;
        pTex->m_uiWidth = w;
        pTex->m_uiHeight = h;
        pTex->m_uiNumMipMaps = 1;
        pTex->m_format = D3DFMT_A8R8G8B8;
        pTex->m_sizeInBytes = w * h * 4;
        R0TexBindName(pNew, uiHash);
        return;
    }
}
#endif

extern "C" void R0TexPld(unsigned uiHash)
{
    const unsigned int* const p = (const unsigned int*)&RedTexture::s_textureHashTable + 1 + (uiHash & 4095u);
    __builtin_prefetch(p); __builtin_prefetch(p + 4096);
}

RedTexture* RedTexture::Find(unsigned int uiHash)
{
    static unsigned int s_uiGen = 0;
    static unsigned int s_uiKey[256];
    static RedTexture* s_pVal[256];
    if (!R0_ITEMFAST())
    {
        return s_textureHashTable.Find(uiHash);
    }
    if (s_uiGen != s_uiGeneration)
    {
        memset(s_uiKey, 0, sizeof(s_uiKey));
        memset(s_pVal, 0, sizeof(s_pVal));
        s_uiGen = s_uiGeneration;
    }

    const unsigned int uiSlot = (uiHash ^ (uiHash >> 13)) & 255u;
    if (uiHash && s_uiKey[uiSlot] == uiHash)
    {
        ++g_r0TexHit;
        return s_pVal[uiSlot];
    }
    ++g_r0TexMiss;
    RedTexture* pTexture = s_textureHashTable.Find(uiHash);
    if (uiHash)
    {
        s_uiKey[uiSlot] = uiHash;
        s_pVal[uiSlot] = pTexture;
    }
    return pTexture;
}

PblList<RedTexture> RedTexture::s_defaultPoolTextures;

const char* kLOCALIZE_TEXTURE_PREFIX = "_LOCALIZE_";

RedTexture::RedTexture(unsigned int uiWidth, unsigned int uiHeight, _D3DFORMAT format,
                       unsigned int uiLevels, unsigned int uiUsage, _D3DPOOL pool,
                       unsigned int uiNameHash)
    : m_uiLastFrameUsed(0)
    , m_uiNameHash(0)
    , m_uiHeight(0)
    , m_uiWidth(0)
    , m_uiDepth(0)
    , m_uiNumMipMaps(0)
    , m_format((_D3DFORMAT)0)
    , m_type(PC_REDTEXTURE_TYPE_NONE)
    , m_pTexture(0)
    , m_pool(pool)
    , m_usage(uiUsage)
    , m_sizeInBytes(0)
{
    pcInit(uiWidth, uiHeight, format, uiLevels, uiUsage, pool, uiNameHash);
}

RedTexture::RedTexture(IDirect3DTexture9* pTexture, unsigned int uiNameHash)
    : m_uiLastFrameUsed(0)
    , m_uiNameHash(0)
    , m_uiHeight(0)
    , m_uiWidth(0)
    , m_uiDepth(0)
    , m_uiNumMipMaps(0)
    , m_format((_D3DFORMAT)0)
    , m_type(PC_REDTEXTURE_TYPE_NONE)
    , m_pTexture(0)
    , m_pool(D3DPOOL_MANAGED)
    , m_usage(0)
    , m_sizeInBytes(0)
{
    pcInit(pTexture, uiNameHash);
}

RedTexture::RedTexture()
    : m_uiLastFrameUsed(0)
    , m_uiNameHash(0)
    , m_uiHeight(0)
    , m_uiWidth(0)
    , m_uiDepth(0)
    , m_uiNumMipMaps(0)
    , m_format((_D3DFORMAT)0)
    , m_type(PC_REDTEXTURE_TYPE_NONE)
    , m_pTexture(0)
    , m_pool(D3DPOOL_MANAGED)
    , m_usage(0)
    , m_sizeInBytes(0)
{
}

RedTexture::~RedTexture()
{
    ++s_uiGeneration;
    if (m_uiNameHash)
    {
        s_textureHashTable.Remove(m_uiNameHash);
    }

    if (m_pTexture)
    {
        m_pTexture->Release();
        m_pTexture = 0;
    }

    if (m_listNode.IsInList())
    {
        s_defaultPoolTextures.Remove(&m_listNode);
    }
}

template <>
void PblList<RedTexture>::Clear()
{
    while (_iCount > 0)
    {
        Node* pNode = _head._pNext;
        Remove(pNode);
    }
}

void RedTexture::Init()
{
    ++s_uiGeneration;
    s_textureHashTable.Clear();

    RedRenderer::pcRegisterResetFunction(&RedTexture::pcReset);

    s_defaultPoolTextures.Clear();
}

void RedTexture::Cleanup()
{
    ++s_uiGeneration;
    RedRenderer::pcUnregisterResetFunction(&RedTexture::pcReset);

    for (PblHashTable<RedTexture, 4096>::Itor it = s_textureHashTable.Begin();
         (RedTexture*)it != (RedTexture*)s_textureHashTable.End(); ++it)
    {
        delete (RedTexture*)it;
    }

    s_textureHashTable.Clear();
}

void RedTexture::Remove(unsigned int uiHash)
{
    RedTexture* pTexture = Find(uiHash);
    if (pTexture)
    {
        delete pTexture;
    }
}

RedTexture* RedTexture::Read(PblFileChunk& chunk)
{
    RedTexture* pTexture = new RedTexture;

    if (!pTexture->_Read(chunk))
    {
        delete pTexture;
        return 0;
    }

    R0TexBindName(pTexture->m_pTexture, pTexture->m_uiNameHash);
#ifdef VITA
    R0ConUiSwap(pTexture, pTexture->m_uiNameHash);
#endif

    RedTexture* pOld = s_textureHashTable.Find(pTexture->m_uiNameHash);
    if (pOld)
    {
        delete pOld;
    }

    s_textureHashTable.Store(pTexture->m_uiNameHash, pTexture);
    ++s_uiGeneration;

    return pTexture;
}

bool RedTexture::_Read(PblFileChunk& chunk)
{
    _D3DFORMAT format = (_D3DFORMAT)0;
    bool bResult = true;

    while (!chunk.IsDone())
    {
        PblFileChunk child = chunk.ReadNextChild();
        switch (child._iId)
        {
        case 0x454D414Eu:
        {
            char acName[256];
            child.ReadString(acName, 256);

            const size_t uiPrefix = strlen(kLOCALIZE_TEXTURE_PREFIX);
            if (!_strnicmp(acName, kLOCALIZE_TEXTURE_PREFIX, uiPrefix))
            {
                const char* pcLanguage = RedLocalizeDB::GetLanguageStr();
                const size_t uiLanguage = strlen(pcLanguage);
                char* pcRest = acName + uiPrefix;
                if (_strnicmp(pcRest, pcLanguage, uiLanguage))
                {
                    bResult = false;
                }
                else
                {
                    char acTemp[256];
                    strlcpy(acTemp, pcRest + uiLanguage + 1, 256);
                    strlcpy(acName, acTemp, 256);
                }
            }

            m_uiNameHash = PblHash(acName);
            R0TexRegName(m_uiNameHash, acName);
            break;
        }

        case 0x4F464E49u:
        {
            _D3DFORMAT aFormats[10];
            const int iNumFormats = child._pFile->Read32();
            for (int i = 0; i < iNumFormats; i++)
            {
                aFormats[i] = (_D3DFORMAT)child._pFile->Read32();
            }
            format = pcChooseFormat(aFormats, iNumFormats);
            break;
        }

        case 0x5F544D46u:
            pcReadFormat(child, format);
            break;
        }
    }

    return bResult;
}

_D3DFORMAT RedTexture::pcChooseFormat(const _D3DFORMAT* aFormats, int iNumFormats)
{
    if (iNumFormats == 1)
    {
        D3DFORMAT format = aFormats[0];
        if (D3DXCheckTextureRequirements(RedRenderer::pcGetDevice(), 0, 0, 0, 0, &format,
                                         D3DPOOL_MANAGED) != D3D_OK
            || format != aFormats[0])
        {
            return D3DFMT_UNKNOWN;
        }
        return aFormats[0];
    }

    const TextureCapsT textureCaps = RedRenderer::pcGetRenderCaps().textureCaps;
    const TextureQualityT textureQuality = RedRenderer::pcGetRenderOptions().textureQuality;

    int iLuminosity = -1;
    int iCompressed = -1;
    int iSmall = -1;
    int iLarge = -1;

    for (int i = 0; i < iNumFormats; i++)
    {
        const int iBytes = pcGetBytesFromFormat(aFormats[i]);
        D3DFORMAT format = aFormats[i];
        if (FAILED(D3DXCheckTextureRequirements(RedRenderer::pcGetDevice(), 0, 0, 0, 0,
                                                &format, D3DPOOL_MANAGED)))
        {
            continue;
        }
        if (format != aFormats[i])
        {
            continue;
        }

        if (pcIsLuminosityFormat(aFormats[i]))
        {
            iLuminosity = i;
        }
        else if (pcIsCompressedFormat(aFormats[i]))
        {
            if (textureCaps == TEXTURE_CAPS_COMPRESSED)
            {
                iCompressed = i;
            }
        }
        else if (iBytes <= 2)
        {
            iSmall = i;
        }
        else if (iBytes <= 4)
        {
            iLarge = i;
        }
    }

    switch (textureQuality)
    {
    case TEXTURE_QUALITY_16BITS:
        if (iLuminosity >= 0)
        {
            return aFormats[iLuminosity];
        }
        if (iSmall >= 0)
        {
            return aFormats[iSmall];
        }
        if (iCompressed >= 0)
        {
            return aFormats[iCompressed];
        }
        if (iLarge >= 0)
        {
            return aFormats[iLarge];
        }
        return D3DFMT_UNKNOWN;

    case TEXTURE_QUALITY_32BITS:
        if (iLuminosity >= 0)
        {
            return aFormats[iLuminosity];
        }
        if (iLarge >= 0)
        {
            return aFormats[iLarge];
        }
        if (iSmall >= 0)
        {
            return aFormats[iSmall];
        }
        if (iCompressed >= 0)
        {
            return aFormats[iCompressed];
        }
        return D3DFMT_UNKNOWN;

    case TEXTURE_QUALITY_COMPRESSED:
        if (iLuminosity >= 0)
        {
            return aFormats[iLuminosity];
        }
        if (iCompressed >= 0)
        {
            return aFormats[iCompressed];
        }
        if (iSmall >= 0)
        {
            return aFormats[iSmall];
        }
        if (iLarge >= 0)
        {
            return aFormats[iLarge];
        }
        return D3DFMT_UNKNOWN;
    }

    return D3DFMT_UNKNOWN;
}

int RedTexture::pcGetBytesFromFormat(_D3DFORMAT format)
{
    switch (format)
    {
    case D3DFMT_A16B16G16R16:
        return 8;

    case D3DFMT_A8R8G8B8:
    case D3DFMT_X8R8G8B8:
    case D3DFMT_A2B10G10R10:
    case D3DFMT_A8B8G8R8:
    case D3DFMT_X8B8G8R8:
    case D3DFMT_G16R16:
    case D3DFMT_A2R10G10B10:
        return 4;

    case D3DFMT_R8G8B8:
        return 3;

    case D3DFMT_R5G6B5:
    case D3DFMT_X1R5G5B5:
    case D3DFMT_A1R5G5B5:
    case D3DFMT_A4R4G4B4:
    case D3DFMT_A8R3G3B2:
    case D3DFMT_X4R4G4B4:
    case D3DFMT_A8L8:
    case D3DFMT_L16:
        return 2;

    case D3DFMT_R3G3B2:
    case D3DFMT_A8:
    case D3DFMT_L8:
    case D3DFMT_A4L4:
        return 1;

    default:
        return 0;
    }
}

void RedTexture::pcInit(unsigned int uiWidth, unsigned int uiHeight, _D3DFORMAT format,
                        unsigned int uiLevels, unsigned int uiUsage, _D3DPOOL pool,
                        unsigned int uiNameHash)
{
    IDirect3DTexture9* pTexture;

    RedRenderer::pcGetDevice()->CreateTexture(uiWidth, uiHeight, uiLevels, uiUsage,
                                             format, pool, &pTexture, 0);
    pcInit(pTexture, uiNameHash);
    pTexture->Release();
}

void RedTexture::pcInit(IDirect3DBaseTexture9* pTexture, unsigned int uiNameHash)
{
    if (m_pTexture)
    {
        m_pTexture->Release();
    }

    m_pTexture = pTexture;
    m_pTexture->AddRef();

    m_uiNumMipMaps = m_pTexture->GetLevelCount();

    switch (m_pTexture->GetType())
    {
    case D3DRTYPE_CUBETEXTURE:
    {
        D3DSURFACE_DESC desc;
        m_type = PC_REDTEXTURE_TYPE_CUBEMAP;
        ((IDirect3DCubeTexture9*)m_pTexture)->GetLevelDesc(0, &desc);
        m_uiWidth = desc.Width;
        m_uiHeight = desc.Height;
        m_format = desc.Format;
        m_usage = desc.Usage;
        m_uiDepth = 1;
        m_pool = desc.Pool;
        break;
    }

    case D3DRTYPE_VOLUMETEXTURE:
    {
        D3DVOLUME_DESC desc;
        m_type = PC_REDTEXTURE_TYPE_VOLUME;
        ((IDirect3DVolumeTexture9*)m_pTexture)->GetLevelDesc(0, &desc);
        m_uiWidth = desc.Width;
        m_uiHeight = desc.Height;
        m_uiDepth = desc.Depth;
        m_format = desc.Format;
        m_usage = desc.Usage;
        m_pool = desc.Pool;
        break;
    }

    case D3DRTYPE_TEXTURE:
    {
        D3DSURFACE_DESC desc;
        m_type = PC_REDTEXTURE_TYPE_TEXTURE;
        ((IDirect3DTexture9*)m_pTexture)->GetLevelDesc(0, &desc);
        m_uiWidth = desc.Width;
        m_uiHeight = desc.Height;
        m_format = desc.Format;
        m_usage = desc.Usage;
        m_uiDepth = 1;
        m_pool = desc.Pool;
        break;
    }

    default:
        break;
    }

    m_uiNameHash = uiNameHash;
    R0TexBindName(pTexture, uiNameHash);
    if (uiNameHash)
    {
        if (s_textureHashTable.Find(uiNameHash))
        {
            s_textureHashTable.Remove(uiNameHash);
        }
        s_textureHashTable.Store(uiNameHash, this);
        ++s_uiGeneration;
    }

    if (m_pool == D3DPOOL_DEFAULT)
    {
        s_defaultPoolTextures.Add(&m_listNode, this);
    }
}

bool RedTexture::pcIsCompressedFormat(_D3DFORMAT format)
{
    return format == D3DFMT_DXT1 || format == D3DFMT_DXT2 || format == D3DFMT_DXT3
        || format == D3DFMT_DXT4 || format == D3DFMT_DXT5;
}

bool RedTexture::pcIsLuminosityFormat(_D3DFORMAT format)
{
    switch (format)
    {
    case D3DFMT_A8:
    case D3DFMT_L8:
    case D3DFMT_A8L8:
    case D3DFMT_A4L4:
    case D3DFMT_L16:
        return true;

    default:
        return false;
    }
}

void RedTexture::pcReadFormat(PblFileChunk& chunk, _D3DFORMAT format)
{
    int iFace = -1;
    unsigned int uiSkip = 0;

    while (!chunk.IsDone())
    {
        PblFileChunk child = chunk.ReadNextChild();
        switch (child._iId)
        {
        case CHUNK_ID('I', 'N', 'F', 'O'):
        {
            const _D3DFORMAT fileFormat = (_D3DFORMAT)child._pFile->Read32();
            if (fileFormat != format)
            {
                return;
            }

            m_format = fileFormat;
            m_uiWidth = child._pFile->Read16();
            m_uiHeight = child._pFile->Read16();
            m_uiDepth = child._pFile->Read16();
            const int iNumMipMaps = child._pFile->Read16();
            const unsigned int uiFlags = child._pFile->Read32();
            m_type = (pcRedTextureTypeT)(uiFlags & 0xff);
            const unsigned int uiBias = (uiFlags >> 8) & 0xff;

            const QualityT textureDetail = RedRenderer::pcGetRenderOptions().textureDetail;
            if (iNumMipMaps == 1 || textureDetail == QUALITY_HIGH)
            {
                uiSkip = 0;
            }
            else
            {
                unsigned int uiSize = m_uiWidth * m_uiDepth * m_uiHeight;
                if (m_format == D3DFMT_DXT1)
                {
                    uiSize >>= 1;
                }
                else if (!pcIsCompressedFormat(m_format))
                {
                    uiSize *= pcGetBytesFromFormat(m_format);
                }

                const unsigned int uiLimit = (textureDetail == QUALITY_LOW) ? 0x40000 : 0x80000;
                for (uiSize >>= uiBias; uiSize > uiLimit; uiSize >>= 2)
                {
                    uiSkip++;
                }
            }

            if (uiSkip > (unsigned int)(iNumMipMaps - 1))
            {
                uiSkip = iNumMipMaps - 1;
            }

            m_uiWidth >>= uiSkip;
            m_uiNumMipMaps = iNumMipMaps - uiSkip;
            if (m_uiWidth < 1)
            {
                m_uiWidth = 1;
            }
            m_uiHeight >>= uiSkip;
            if (m_uiHeight < 1)
            {
                m_uiHeight = 1;
            }
            m_uiDepth >>= uiSkip;
            if (m_uiDepth < 1)
            {
                m_uiDepth = 1;
            }

            HRESULT hr;
            if (m_type == PC_REDTEXTURE_TYPE_VOLUME)
            {
                IDirect3DVolumeTexture9* pVolume;
                hr = RedRenderer::pcGetDevice()->CreateVolumeTexture(
                    m_uiWidth, m_uiHeight, m_uiDepth, m_uiNumMipMaps, 0, m_format,
                    D3DPOOL_MANAGED, &pVolume, 0);
                m_pTexture = pVolume;
            }
            else if (m_type == PC_REDTEXTURE_TYPE_CUBEMAP)
            {
                IDirect3DCubeTexture9* pCube;
                hr = RedRenderer::pcGetDevice()->CreateCubeTexture(
                    m_uiWidth, m_uiNumMipMaps, 0, m_format, D3DPOOL_MANAGED, &pCube, 0);
                m_pTexture = pCube;
            }
            else if (m_type == PC_REDTEXTURE_TYPE_TEXTURE)
            {
                IDirect3DTexture9* pTexture;
                hr = RedRenderer::pcGetDevice()->CreateTexture(
                    m_uiWidth, m_uiHeight, m_uiNumMipMaps, 0, m_format, D3DPOOL_MANAGED,
                    &pTexture, 0);
                m_pTexture = pTexture;
            }
            else
            {
                break;
            }

            if (FAILED(hr))
            {
                return;
            }
            break;
        }

        case CHUNK_ID('F', 'A', 'C', 'E'):
            ++iFace;
            while (!child.IsDone())
            {
                PblFileChunk level = child.ReadNextChild();
                if (level._iId == CHUNK_ID('L', 'V', 'L', '_'))
                {
                    pcReadLevel(level, uiSkip, iFace);
                }
            }
            break;
        }
    }
}

void RedTexture::pcReadLevel(PblFileChunk& chunk, unsigned int uiSkip, int iFace)
{
    int iSize = 0;
    unsigned int uiLevel = 0;

    while (!chunk.IsDone())
    {
        PblFileChunk child = chunk.ReadNextChild();
        switch (child._iId)
        {
        case CHUNK_ID('I', 'N', 'F', 'O'):
        {
            const unsigned int uiFileLevel = child._pFile->Read32();
            iSize = child._pFile->Read32();
            if (uiFileLevel < uiSkip)
            {
                return;
            }
            uiLevel = uiFileLevel - uiSkip;
            break;
        }

        case CHUNK_ID('B', 'O', 'D', 'Y'):
        {
            if (m_type == PC_REDTEXTURE_TYPE_VOLUME)
            {
                IDirect3DVolumeTexture9* pVolume = (IDirect3DVolumeTexture9*)m_pTexture;
                D3DLOCKED_BOX box;
                D3DVOLUME_DESC desc;
                pVolume->LockBox(uiLevel, &box, 0, 0);
                pVolume->GetLevelDesc(uiLevel, &desc);

                const bool bCompressed = pcIsCompressedFormat(desc.Format);
                const int iRowBytes = bCompressed ? 0 : pcGetBytesFromFormat(desc.Format) * desc.Width;
                const int iSliceBytes =
                    bCompressed ? 0 : pcGetBytesFromFormat(desc.Format) * desc.Height * desc.Width;

                if ((box.SlicePitch && iSliceBytes % box.SlicePitch)
                    || (box.RowPitch && iRowBytes % box.RowPitch))
                {
                    char* pSlice = (char*)box.pBits;
                    for (unsigned int z = 0; z < desc.Depth; z++)
                    {
                        m_sizeInBytes += desc.Height * iRowBytes;
                        char* pRow = pSlice;
                        for (unsigned int y = 0; y < desc.Height; y++)
                        {
                            child._pFile->ReadData(pRow, iRowBytes);
                            pRow += box.RowPitch;
                        }
                        pSlice += box.SlicePitch;
                    }
                }
                else
                {
                    m_sizeInBytes += iSize;
                    child._pFile->ReadData(box.pBits, iSize);
                }

                pVolume->UnlockBox(uiLevel);
            }
            else if (m_type == PC_REDTEXTURE_TYPE_CUBEMAP)
            {
                IDirect3DCubeTexture9* pCube = (IDirect3DCubeTexture9*)m_pTexture;
                D3DLOCKED_RECT rect;
                D3DSURFACE_DESC desc;
                pCube->LockRect((D3DCUBEMAP_FACES)iFace, uiLevel, &rect, 0, 0);
                pCube->GetLevelDesc(uiLevel, &desc);

                const int iRowBytes = pcIsCompressedFormat(desc.Format)
                                          ? 0
                                          : pcGetBytesFromFormat(desc.Format) * desc.Width;

                if (rect.Pitch && iRowBytes % rect.Pitch)
                {
                    m_sizeInBytes += iRowBytes * desc.Height;
                    char* pRow = (char*)rect.pBits;
                    for (unsigned int y = 0; y < desc.Height; y++)
                    {
                        child._pFile->ReadData(pRow, iRowBytes);
                        pRow += rect.Pitch;
                    }
                }
                else
                {
                    child._pFile->ReadData(rect.pBits, iSize);
                    m_sizeInBytes += iSize;
                }

                pCube->UnlockRect((D3DCUBEMAP_FACES)iFace, uiLevel);
            }
            else if (m_type == PC_REDTEXTURE_TYPE_TEXTURE)
            {
                IDirect3DTexture9* pTexture = (IDirect3DTexture9*)m_pTexture;
                D3DLOCKED_RECT rect;
                D3DSURFACE_DESC desc;
                pTexture->LockRect(uiLevel, &rect, 0, 0);
                pTexture->GetLevelDesc(uiLevel, &desc);

                const int iRowBytes = pcIsCompressedFormat(desc.Format)
                                          ? 0
                                          : pcGetBytesFromFormat(desc.Format) * desc.Width;

                if (rect.Pitch && iRowBytes % rect.Pitch)
                {
                    m_sizeInBytes += iRowBytes * desc.Height;
                    char* pRow = (char*)rect.pBits;
                    for (unsigned int y = 0; y < desc.Height; y++)
                    {
                        child._pFile->ReadData(pRow, iRowBytes);
                        pRow += rect.Pitch;
                    }
                }
                else
                {
                    child._pFile->ReadData(rect.pBits, iSize);
                    m_sizeInBytes += iSize;
                }

                pTexture->UnlockRect(uiLevel);
            }
            break;
        }
        }
    }
}

void RedTexture::pcReset(ResetFlagsT eFlags)
{
    if (eFlags & RESETFLAGS_FREE_RESOURCES)
    {
        for (PblList<RedTexture>::Itor it = s_defaultPoolTextures.Begin();
             (RedTexture*)it != (RedTexture*)s_defaultPoolTextures.End(); ++it)
        {
            if (it->m_pTexture)
            {
                it->m_pTexture->Release();
                it->m_pTexture = 0;
            }
        }
    }

    if (eFlags & RESETFLAGS_CREATE_RESOURCES)
    {
        for (PblList<RedTexture>::Itor it = s_defaultPoolTextures.Begin();
             (RedTexture*)it != (RedTexture*)s_defaultPoolTextures.End(); ++it)
        {
            if (it->m_type == PC_REDTEXTURE_TYPE_VOLUME)
            {
                IDirect3DVolumeTexture9* pVolume;
                RedRenderer::pcGetDevice()->CreateVolumeTexture(
                    it->m_uiWidth, it->m_uiHeight, it->m_uiDepth, it->m_uiNumMipMaps,
                    it->m_usage, it->m_format, it->m_pool, &pVolume, 0);
                it->m_pTexture = pVolume;
            }
            else if (it->m_type == PC_REDTEXTURE_TYPE_CUBEMAP)
            {
                IDirect3DCubeTexture9* pCube;
                RedRenderer::pcGetDevice()->CreateCubeTexture(
                    it->m_uiWidth, it->m_uiNumMipMaps, it->m_usage, it->m_format,
                    it->m_pool, &pCube, 0);
                it->m_pTexture = pCube;
            }
            else if (it->m_type == PC_REDTEXTURE_TYPE_TEXTURE)
            {
                IDirect3DTexture9* pTexture;
                RedRenderer::pcGetDevice()->CreateTexture(
                    it->m_uiWidth, it->m_uiHeight, it->m_uiNumMipMaps, it->m_usage,
                    it->m_format, it->m_pool, &pTexture, 0);
                it->m_pTexture = pTexture;
            }
        }
    }
}
