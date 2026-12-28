#include <windows.h>
#include <string.h>

#include "RedLocalizeDB.h"

#include "Battlefront2/Source/GameMemory.h"
#include "PebbleFL/Common/PblChunk.h"
#include "PebbleFL/Common/PblFile.h"
#include "PebbleFL/Common/PblHashTable.h"
#include "PebbleFL/Common/PblUnicode.h"
#include "RedEngineFL/Memory/RedMemory.h"
#include "RedEngineFL/Interface/RedFont.h"

FLLocalizeEntry* mPatchLocalizeFile;

void __cdecl PblTraceP(const char* Format, ...);
extern "C" void Stage4Log(const char* fmt, ...);

#include <stdlib.h>
extern "C" int R0VitaCtlOn(void);
static const struct { const char* from; const char* to; } kR0Keys[] = {
    { "[MOUSE WHEEL UP] or [MOUSE WHEEL DOWN]", "\014" },
    { "[ENTER] or [MOUSE BUTTON 1]", "\001" },
    { "[MOUSE BUTTON 1]", "\006" }, { "[Mouse Button 1]", "\006" },
    { "[MOUSE BUTTON 2]", "\016" },
    { "[SPACEBAR]", "\001" }, { "[SPACE]", "\001" }, { "[SHIFT]", "\005" },
    { "[E]", "\004" }, { "[Q]", "\003" }, { "[F]", "\003" }, { "[M]", "\007" },
    { "[Z]", "\017" }, { "[1]", "\014" }, { "[2]", "\013" },
    { "[W]", "\020 up" }, { "[S]", "\020 down" },
    { "[A]", "\020 left" }, { "[D]", "\020 right" },
    { "'Accept' (default [F1])", "\013" }, { "'Decline' (default [F2])", "\014" }, { "[F1]", "\013" }, { "[F2]", "\014" },
    { "'Map' key", "\007" }, { "'Enter/Use' key", "\004" }, { "'Lock Target' key", "\003" },
};

extern "C" int R0LangChoice(void);
extern "C" void R0LangActive(int id);
extern "C" unsigned R0LangScan(const char* winPath);
struct R0Key { const char* from; const char* to; };
static const R0Key kR0KeysEs[] = {
    { "[RUEDA DEL RAT\323N ARRIBA] o [RUEDA DEL RAT\323N ABAJO]", "\014" }, { "[INTRO] o [BOT\323N 1 DEL RAT\323N]", "\001" },
    { "[BOT\323N 1 DEL RAT\323N]", "\006" }, { "[BOT\323N 2 DEL RAT\323N]", "\016" }, { "[BARRA ESPACIADORA]", "\001" },
    { "[ESPACIO]", "\001" }, { "[MAY\332S]", "\005" }, { "[E]", "\004" }, { "[Q]", "\003" }, { "[F]", "\003" }, { "[M]", "\007" },
    { "[Z]", "\017" }, { "[1]", "\014" }, { "[2]", "\013" }, { "[F1]", "\013" }, { "[F2]", "\014" },
    { "[W]", "\020 arriba" }, { "[S]", "\020 abajo" }, { "[A]", "\020 izquierda" }, { "[D]", "\020 derecha" },
    { "'Mapa'", "\007" }, { "'Entrar/Usar'", "\004" }, { "'Fijar objetivo'", "\003" }, { 0, 0 } };
static const R0Key kR0KeysIt[] = {
    { "[ROTELLINA SU] o [ROTELLINA GI\331]", "\014" }, { "[INVIO] o [PULSANTE 1 MOUSE]", "\001" },
    { "[PULSANTE 1 MOUSE]", "\006" }, { "[PULSANTE 2 MOUSE]", "\016" }, { "[SPAZIO]", "\001" }, { "[MAIUSC]", "\005" },
    { "[E]", "\004" }, { "[Q]", "\003" }, { "[F]", "\003" }, { "[M]", "\007" },
    { "[Z]", "\017" }, { "[1]", "\014" }, { "[2]", "\013" }, { "[F1]", "\013" }, { "[F2]", "\014" },
    { "[W]", "\020 su" }, { "[S]", "\020 gi\371" }, { "[A]", "\020 sinistra" }, { "[D]", "\020 destra" },
    { "'Mappa'", "\007" }, { "'Invio/Usa'", "\004" }, { "'Aggancia bersaglio'", "\003" }, { 0, 0 } };
static const R0Key kR0KeysFr[] = {
    { "[MOLETTE HAUT] ou [MOLETTE BAS]", "\014" }, { "[ENTR\311E] ou sur [SOURIS 1]", "\001" }, { "[ENTR\311E] ou [SOURIS 1]", "\001" },
    { "[SOURIS 1]", "\006" }, { "[BOUTON 1 SOURIS]", "\006" }, { "[Bouton 1 Souris]", "\006" },
    { "[SOURIS 2]", "\016" }, { "[BOUTON 2 SOURIS]", "\016" }, { "[ESPACE]", "\001" }, { "[MAJ]", "\005" },
    { "[E]", "\004" }, { "[A]", "\003" }, { "[F]", "\003" }, { "[,]", "\007" },
    { "[W]", "\017" }, { "[1]", "\014" }, { "[2]", "\013" }, { "[F1]", "\013" }, { "[F2]", "\014" },
    { "[Z]", "\020 haut" }, { "[S]", "\020 bas" }, { "[Q]", "\020 gauche" }, { "[D]", "\020 droite" },
    { "'Carte'", "\007" }, { "'Entrer/Utiliser'", "\004" }, { "'Verrouiller'", "\003" }, { 0, 0 } };
static const R0Key kR0KeysDe[] = {
    { "[MAUSRAD AUF] oder [MAUSRAD AB]", "\014" }, { "[EINGABE] oder [MAUSTASTE 1]", "\001" },
    { "[MAUSTASTE 1]", "\006" }, { "[Maustaste 1]", "\006" }, { "[MAUSTASTE 2]", "\016" }, { "[LEERTASTE]", "\001" },
    { "[UMSCHALTEN]", "\005" }, { "[E]", "\004" }, { "[Q]", "\003" }, { "[F]", "\003" }, { "[M]", "\007" },
    { "[Y]", "\017" }, { "[1]", "\014" }, { "[2]", "\013" }, { "[F1]", "\013" }, { "[F2]", "\014" },
    { "[W]", "\020 oben" }, { "[S]", "\020 unten" }, { "[A]", "\020 links" }, { "[D]", "\020 rechts" },
    { "'Karte'", "\007" }, { "'Einsteigen/Benutzen'", "\004" }, { "'Ziele erfassen'", "\003" }, { 0, 0 } };

static const unsigned short* R0InTable(const FLLocalizeEntry* pTable, unsigned uHash)
{
    for (const FLLocalizeEntry* p = pTable; p && p->mEntryLen; p = (const FLLocalizeEntry*)((const char*)p + p->mEntryLen))
        if ((unsigned)p->mEntryHash == uHash) return p->mData;
    return 0;
}

static FLLocalizeEntry* R0KeyHintsLang(FLLocalizeEntry* pEntry, const R0Key* pKeys, const FLLocalizeEntry* pTable)
{
    enum { kMax = 2000 };
    static unsigned short aOut[kMax + 48];
    const unsigned short* s = pEntry->mData;
    unsigned n = 0;
    bool bHit = false;
    if ((unsigned)pEntry->mEntryHash == 0xADD5467Cu)
    {
        const unsigned short* apYesNo[2] = { R0InTable(pTable, 0x8F8DF979u)  , R0InTable(pTable, 0x9DBDB4FDu)   };
        if (apYesNo[0] && apYesNo[1])
        {
            while (*s && *s != '\r' && *s != '\n' && n < 400) aOut[n++] = *s++;
            aOut[n++] = '\n';
            for (int i = 0; i < 2; ++i)
            {
                for (const unsigned short* q = apYesNo[i]; *q && n < 500; ++q) aOut[n++] = *q;
                if (!i) { aOut[n++] = ' '; aOut[n++] = 0x7F00 + 015 - 1; aOut[n++] = ' '; }
            }
            while (*s) ++s;
            bHit = true;
        }
    }
    while (*s && n < kMax)
    {
        const R0Key* k = pKeys;
        unsigned uLen = 0;
        if (*s == '[' || *s == '\'')
            for (; k->from; ++k)
            {
                for (uLen = 0; k->from[uLen] && s[uLen] == (unsigned char)k->from[uLen]; ++uLen) {}
                if (!k->from[uLen]) break;
            }
        else { aOut[n++] = *s++; continue; }
        if (!k->from) { aOut[n++] = *s++; continue; }
        for (const char* q = k->to; *q; ++q) aOut[n++] = (unsigned short)((unsigned char)*q < 0x20 ? 0x7F00 + *q - 1 : (unsigned char)*q);
        s += uLen;
        bHit = true;
    }
    if (!bHit || *s) return pEntry;
    aOut[n++] = 0;
    const size_t uHead = (size_t)((const char*)pEntry->mData - (const char*)pEntry);
    FLLocalizeEntry* pNew = (FLLocalizeEntry*)malloc(uHead + n * 2 + 2);
    if (!pNew) return pEntry;
    memcpy(pNew, pEntry, uHead);
    memcpy((char*)pNew + uHead, aOut, n * 2);
    return pNew;
}

static FLLocalizeEntry* R0KeyHints(FLLocalizeEntry* pEntry, int iLang, const FLLocalizeEntry* pTable)
{
    if (!R0VitaCtlOn()) return pEntry;
    const R0Key* pKeys = iLang == eLANG_SPANISH ? kR0KeysEs : iLang == eLANG_ITALIAN ? kR0KeysIt
                       : iLang == eLANG_FRENCH ? kR0KeysFr : iLang == eLANG_GERMAN ? kR0KeysDe : 0;
    if (pKeys) return R0KeyHintsLang(pEntry, pKeys, pTable);
    const unsigned short* s = pEntry->mData;
    bool bAny = false;
    for (const unsigned short* p = s; *p && !bAny; ++p) bAny = *p == '[' || *p == '\'';
    if (!bAny) return pEntry;
    static unsigned short aOut[2048];
    unsigned n = 0;
    bool bHit = false;
    if (pEntry->mEntryHash == 0xADD5467C && s[0] == 'Y' && s[1] == 'o' && s[2] == 'u')
    {
        static const char kHero[] = "Play as %s?\nYes \015 No";
        for (const char* q = kHero; *q; ++q) aOut[n++] = (unsigned short)(*q < 0x20 && *q != '\n' ? 0x7F00 + *q - 1 : *q);
        while (*s) ++s;
        bHit = true;
    }
    while (*s && n < 2000)
    {
        unsigned k = 0;
        unsigned uLen = 0;
        if (*s == '[' || *s == '\'')
            for (; k < sizeof(kR0Keys) / sizeof(kR0Keys[0]); ++k)
            {
                for (uLen = 0; kR0Keys[k].from[uLen] && s[uLen] == (unsigned short)kR0Keys[k].from[uLen]; ++uLen) {}
                if (!kR0Keys[k].from[uLen]) break;
            }
        else k = sizeof(kR0Keys) / sizeof(kR0Keys[0]);
        if (k < sizeof(kR0Keys) / sizeof(kR0Keys[0]))
        {
            for (const char* q = kR0Keys[k].to; *q; ++q) aOut[n++] = (unsigned short)(*q < 0x20 ? 0x7F00 + *q - 1 : *q);
            s += uLen;
            bHit = true;
        }
        else aOut[n++] = *s++;
    }
    if (!bHit || *s) return pEntry;
    aOut[n++] = 0;
    const size_t uHead = (size_t)((const char*)pEntry->mData - (const char*)pEntry);
    FLLocalizeEntry* pNew = (FLLocalizeEntry*)malloc(uHead + n * 2 + 2);
    if (!pNew) return pEntry;
    memcpy(pNew, pEntry, uHead);
    memcpy((char*)pNew + uHead, aOut, n * 2);
    return pNew;
}

FLLocalizeEntry* mMasterLocalizeFile;

bool gbDeterminedLang;

eGAMELANGUAGE gUseLang;

static int mSkipCount;

PblHashTable<FLLocalizeEntry, 16384> sMasterLocalizeHash;

char const* gLanguageStr;

eGAMELANGUAGE gForceLang = eLANG_AUTODETERMINE;

namespace PblBuildType
{

eGAMELANGUAGE gForceLang1 = eLANG_UNRESTRICTED;

eGAMELANGUAGE gForceLang2 = eLANG_UNRESTRICTED;

eGAMELANGUAGE gForceLang3 = eLANG_UNRESTRICTED;

bool gDemoEnglishOnly = true;

bool gDemoBuild;
}

namespace RedLocalizeDB
{

void SetSkipCount(int count)
{
    mSkipCount = count;
}

void PickLanguage()
{
    gUseLang = eLANG_ENGLISH;

    eGAMELANGUAGE eLang;
    switch (PRIMARYLANGID(GetUserDefaultLangID()))
    {
    case LANG_FRENCH:   eLang = eLANG_FRENCH;   break;
    case LANG_SPANISH:  eLang = eLANG_SPANISH;  break;
    case LANG_GERMAN:   eLang = eLANG_GERMAN;   break;
    case LANG_ITALIAN:  eLang = eLANG_ITALIAN;  break;
    case LANG_JAPANESE: eLang = eLANG_JAPANESE; break;
    case LANG_POLISH:   eLang = eLANG_POLISH;   break;
    case LANG_THAI:     eLang = eLANG_THAI;     break;
    case LANG_NEUTRAL:
    case LANG_ARABIC:
    case LANG_BULGARIAN:
    case LANG_CATALAN:
    case LANG_CHINESE:
    case LANG_CZECH:
    case LANG_DANISH:
    case LANG_GREEK:
    case LANG_ENGLISH:
    case LANG_FINNISH:
    case LANG_HEBREW:
    case LANG_HUNGARIAN:
    case LANG_ICELANDIC:
    case LANG_KOREAN:
    case LANG_DUTCH:
    case LANG_NORWEGIAN:
    case LANG_PORTUGUESE:
    case LANG_ROMANIAN:
    case LANG_RUSSIAN:
    case LANG_SERBIAN:
    case LANG_SLOVAK:
    case LANG_ALBANIAN:
    case LANG_SWEDISH:
    case LANG_TURKISH:
    case LANG_URDU:
    case LANG_INDONESIAN:
    case LANG_UKRAINIAN:
    case LANG_BELARUSIAN:
    case LANG_SLOVENIAN:
    case LANG_ESTONIAN:
    case LANG_LATVIAN:
    case LANG_LITHUANIAN:
    case LANG_FARSI:
    case LANG_VIETNAMESE:
    case LANG_ARMENIAN:
    case LANG_AZERI:
    case LANG_BASQUE:
    case LANG_MACEDONIAN:
    case LANG_AFRIKAANS:
    case LANG_GEORGIAN:
    case LANG_FAEROESE:
    case LANG_HINDI:
    case LANG_MALAY:
    case LANG_KAZAK:
    case LANG_KYRGYZ:
    case LANG_SWAHILI:
    case LANG_UZBEK:
    case LANG_TATAR:
    case LANG_BENGALI:
    case LANG_PUNJABI:
    case LANG_GUJARATI:
    case LANG_ORIYA:
    case LANG_TAMIL:
    case LANG_TELUGU:
    case LANG_KANNADA:
    case LANG_MALAYALAM:
    case LANG_ASSAMESE:
    case LANG_MARATHI:
    case LANG_SANSKRIT:
    case LANG_MONGOLIAN:
    case LANG_GALICIAN:
    case LANG_KONKANI:
    case LANG_MANIPURI:
    case LANG_SINDHI:
    case LANG_SYRIAC:
    case LANG_KASHMIRI:
    case LANG_NEPALI:
    case LANG_DIVEHI:
    case LANG_INVARIANT:
        eLang = eLANG_ENGLISH;
        break;
    default:            eLang = eLANG_ENGLISH;  break;
    }

    if (PblBuildType::gDemoBuild && PblBuildType::gDemoEnglishOnly)
    {
        eLang = eLANG_ENGLISH;
    }

    if (PblBuildType::gForceLang1 >= 0 && eLang != PblBuildType::gForceLang1
        && eLang != PblBuildType::gForceLang2 && eLang != PblBuildType::gForceLang3)
    {
        eLang = PblBuildType::gForceLang1;
    }

    if (const int iChoice = R0LangChoice())
    {
        eLang = (eGAMELANGUAGE)iChoice;
    }

    if (gForceLang != eLANG_AUTODETERMINE)
    {
        eLang = gForceLang;
    }

    gUseLang = eLang;

    switch (gUseLang)
    {
    case eLANG_ENGLISH:  gLanguageStr = "english";    break;
    case eLANG_SPANISH:  gLanguageStr = "spanish";    break;
    case eLANG_ITALIAN:  gLanguageStr = "italian";    break;
    case eLANG_FRENCH:   gLanguageStr = "french";     break;
    case eLANG_GERMAN:   gLanguageStr = "german";     break;
    case eLANG_JAPANESE: gLanguageStr = "japanese";   break;
    case eLANG_UK:       gLanguageStr = "uk_english"; break;
    case eLANG_THAI:     gLanguageStr = "thai";       break;
    case eLANG_POLISH:   gLanguageStr = "polish";     break;
    default:             gLanguageStr = "english";    break;
    }

    gbDeterminedLang = true;
    R0LangActive((int)gUseLang);
}

static FLLocalizeEntry* s_apR0Pending[16];
static int s_r0PendingN = 0;
static PblHashTable<FLLocalizeEntry, 16384> s_r0Fallback;
static int s_r0FallbackN = 0;
static bool s_r0AddonNoLang = false;

// Some mods ship a table for this language with names left empty. Those show the mod's English text.
// Texts the game itself leaves empty (the first English table after a reset is the game's) stay empty.
static int s_r0TableN = 0;
static bool s_abR0PendingMod[16];
static unsigned s_auR0StockEmpty[64];
static int s_r0StockEmptyN = 0;
static bool R0StockEmpty(unsigned uHash)
{
    for (int i = 0; i < s_r0StockEmptyN; ++i)
        if (s_auR0StockEmpty[i] == uHash) return true;
    return false;
}

static bool s_r0FallbackDead = false;
static void R0FallbackFree()
{
    s_r0FallbackDead = false;
    PblHashTable<FLLocalizeEntry, 16384>::Itor it = s_r0Fallback.Begin();
    for (int i = s_r0Fallback.GetNumEntries(); i > 0; --i, ++it) free((FLLocalizeEntry*)it);
    s_r0Fallback.Clear();
}

static bool R0EnglishBelow()
{
    return gUseLang != eLANG_ENGLISH;
}

static FLLocalizeEntry* R0NextEntry(FLLocalizeEntry* p)
{
    return (FLLocalizeEntry*)((char*)p + p->mEntryLen);
}

static int R0CmpEntry(const void* a, const void* b)
{
    const unsigned x = (unsigned)(*(FLLocalizeEntry* const*)a)->mEntryHash, y = (unsigned)(*(FLLocalizeEntry* const*)b)->mEntryHash;
    return x < y ? -1 : x > y;
}

static bool R0SameText(const unsigned short* a, const unsigned short* b)
{
    while (*a && *a == *b) { ++a; ++b; }
    return *a == *b;
}

static void R0LocalizeFlush()
{

    FLLocalizeEntry** apBase = 0;
    int iBase = 0;
    if (s_r0AddonNoLang && s_r0PendingN > 1)
    {
        for (FLLocalizeEntry* p = s_apR0Pending[0]; p->mEntryLen; p = R0NextEntry(p)) ++iBase;
        apBase = (FLLocalizeEntry**)malloc((iBase + 1) * sizeof(*apBase));
        if (apBase)
        {
            iBase = 0;
            for (FLLocalizeEntry* p = s_apR0Pending[0]; p->mEntryLen; p = R0NextEntry(p)) apBase[iBase++] = p;
            qsort(apBase, iBase, sizeof(*apBase), R0CmpEntry);
        }
    }
    if (s_r0PendingN && !s_abR0PendingMod[0])
    {
        for (FLLocalizeEntry* p = s_apR0Pending[0]; p->mEntryLen && s_r0StockEmptyN < 64; p = R0NextEntry(p))
        {
            const FLLocalizeEntry* pHave = p->mData[0] ? sMasterLocalizeHash.Find(p->mEntryHash) : 0;
            if (pHave && !pHave->mData[0]) s_auR0StockEmpty[s_r0StockEmptyN++] = (unsigned)p->mEntryHash;
        }
    }
    int iKept = 0, iOver = 0, iFill = 0;
    for (int t = s_r0PendingN - 1; t >= 0; --t)
    {
        for (FLLocalizeEntry* p = s_apR0Pending[t]; p->mEntryLen; p = R0NextEntry(p))
        {
            const FLLocalizeEntry* pHave = sMasterLocalizeHash.Find(p->mEntryHash);
            bool bTake = !pHave;
            bool bOver = false;
            const bool bFill = pHave && !pHave->mData[0] && p->mData[0] && s_abR0PendingMod[t] && !R0StockEmpty((unsigned)p->mEntryHash);
            if (bFill) bTake = true;
            if (!bTake && apBase && t > 0)
            {
                FLLocalizeEntry* const* pp = (FLLocalizeEntry* const*)bsearch(&p, apBase, iBase, sizeof(*apBase), R0CmpEntry);
                bOver = bTake = pp && !R0SameText((*pp)->mData, p->mData);
            }
            if (!bTake || s_r0FallbackN >= 12000 || s_r0Fallback.Find(p->mEntryHash)) continue;
            FLLocalizeEntry* pNew = (FLLocalizeEntry*)malloc(p->mEntryLen + 4);
            if (!pNew) continue;
            memcpy(pNew, p, p->mEntryLen);
            memset((char*)pNew + p->mEntryLen, 0, 4);
            FLLocalizeEntry* pShow = R0KeyHints(pNew, eLANG_ENGLISH, 0);
            if (pShow != pNew) free(pNew);
            s_r0Fallback.Store(p->mEntryHash, pShow);
            ++s_r0FallbackN;
            if (bOver) { sMasterLocalizeHash.Remove(p->mEntryHash); ++iOver; }
            else if (bFill) { sMasterLocalizeHash.Remove(p->mEntryHash); ++iFill; }
            ++iKept;
        }
    }
    for (int t = 0; t < s_r0PendingN; ++t) free(s_apR0Pending[t]);
    if (apBase) free(apBase);
    Stage4Log("R0LANG English below %s: %d strings (%d changed by the mod, %d left empty by the mod) from %d table(s)", gLanguageStr, iKept, iOver, iFill, s_r0PendingN);
    s_r0PendingN = 0;
}

static void R0ReadEnglishBelow(PblFileChunk& chunk)
{
    const int iSize = chunk._iSize;
    if (s_r0PendingN == 16) R0LocalizeFlush();
    FLLocalizeEntry* p = iSize > 0 ? (FLLocalizeEntry*)malloc(iSize + 8) : 0;
    if (!p) return;
    chunk._pFile->ReadData(p, iSize);
    memset((char*)p + iSize, 0, 8);
    s_abR0PendingMod[s_r0PendingN] = s_r0TableN++ > 0;
    s_apR0Pending[s_r0PendingN++] = p;
}

void R0LocalizeFinish()
{
    if (s_r0PendingN) R0LocalizeFlush();
    s_r0AddonNoLang = false;
}

bool R0SkipStockText(const char* pcModCore)
{
    if (!gbDeterminedLang) PickLanguage();
    if (!R0EnglishBelow()) return true;
    s_r0AddonNoLang = (R0LangScan(pcModCore) & (1u << (int)gUseLang)) == 0;
    Stage4Log("R0LANG mod core %s: %s table %s", pcModCore, gLanguageStr, s_r0AddonNoLang ? "missing, stock text stays" : "there");
    return !s_r0AddonNoLang;
}

const unsigned short* Find(unsigned int uiHash, bool bNullIfMissing)
{
    switch (uiHash)
    {
    case 0xb0a4d342:

        return (const unsigned short*)L"Cannot join: does not exist";
    case 0xe6407c4d:

        return (const unsigned short*)L"Cannot join: unable to connect";
    }

    FLLocalizeEntry* pEntry = sMasterLocalizeHash.Find(uiHash);
    if (s_r0PendingN && (!pEntry || !pEntry->mData[0]))
    {
        R0LocalizeFlush();
        pEntry = sMasterLocalizeHash.Find(uiHash);
    }
    if (!pEntry && s_r0FallbackN) pEntry = s_r0Fallback.Find(uiHash);
    if (!pEntry)
    {

        return bNullIfMissing ? 0 : (const unsigned short*)L"[NULL]";
    }
    return pEntry->mData;
}

void ForceLanguageID(eGAMELANGUAGE eLanguage)
{
    if (eLanguage == eLANG_JAPANESE)
    {
        RedFont::sJapaneseOnly = true;
        gForceLang = eLanguage;
    }
    else if (eLanguage >= eLANG_AUTODETERMINE && eLanguage < eLANG_MAX)
    {
        gForceLang = eLanguage;
    }
}

void GetLocalizedString(unsigned short* pusBuffer, unsigned int uiSize, unsigned int uiHash)
{
    memset(pusBuffer, 0, uiSize);
    const unsigned short* pusString = Find(uiHash, false);
    if (pusString)
    {
        PblUnicode::ustrncpy(pusBuffer, pusString, uiSize - 1);
    }
}

eGAMELANGUAGE GetLanguageID()
{
    if (!gbDeterminedLang)
    {
        PickLanguage();
    }

    return gUseLang;
}

int R0AnyLanguage() { const int i = (int)GetLanguageID(); return i != 0 && i != 6; }

char const* GetLanguageStr()
{
    if (!gbDeterminedLang)
    {
        PickLanguage();
    }

    return gLanguageStr;
}

bool Read(PblFileChunk& chunk)
{
    if (!gbDeterminedLang)
    {
        PickLanguage();
    }

    bool bLanguage = false;
    bool bEnglish = false;
    if (s_r0FallbackDead) R0FallbackFree();
    while (!chunk.IsDone())
    {
        PblFileChunk child = chunk.ReadNextChild();
        switch (child._iId)
        {
        case 0x454D414Eu:
        {
            char acName[256];
            child.ReadString(acName, 256);
            bLanguage = _stricmp(acName, gLanguageStr) == 0;
            bEnglish = !bLanguage && R0EnglishBelow() && _stricmp(acName, "english") == 0;
            break;
        }
        case 0x59444F42u:
            if (bLanguage)
            {
                if (mSkipCount)
                {
                    --mSkipCount;
                }
                else
                {
                    ReadMasterLocalizeFile(child);
                }
            }
            else if (bEnglish)
            {
                R0ReadEnglishBelow(child);
            }
            break;
        default:
            PblTraceP("Uhoh? Unknown chunk %08X\n", child._iId);
            break;
        }
    }

    return bLanguage;
}

void ReadMasterLocalizeFile(PblFileChunk& chunk)
{
    const int iSize = chunk._iSize;
    mMasterLocalizeFile = (FLLocalizeEntry*)RedAllocFromHeap(GameMemory::RunTimeHeap, iSize, 0);
    chunk._pFile->ReadData(mMasterLocalizeFile, iSize);

    for (FLLocalizeEntry* pEntry = mMasterLocalizeFile; pEntry->mEntryLen;
         pEntry = (FLLocalizeEntry*)((char*)pEntry + pEntry->mEntryLen))
    {
        if (!sMasterLocalizeHash.Find(pEntry->mEntryHash))
        {
            sMasterLocalizeHash.Store(pEntry->mEntryHash, R0KeyHints(pEntry, (int)gUseLang, mMasterLocalizeFile));
        }
    }
}

}

void RedLocalizeDB::Reset()
{
    sMasterLocalizeHash.Clear();
    for (int t = 0; t < s_r0PendingN; ++t) free(s_apR0Pending[t]);
    s_r0PendingN = 0;
    s_r0TableN = 0;
    s_r0StockEmptyN = 0;
    if (s_r0FallbackN) s_r0FallbackDead = true;
    s_r0FallbackN = 0;
    gbDeterminedLang = false;
    mMasterLocalizeFile = 0;
    mPatchLocalizeFile = 0;
}
