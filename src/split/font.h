
#include <ft2build.h>
#include FT_FREETYPE_H

struct RealGlyph
{
    float u0 = 0.0f, v0 = 0.0f, u1 = 0.0f, v1 = 0.0f;
    int w = 0, h = 0;
    int bearingX = 0;
    int bearingY = 0;
    int advance = 0;
};

struct RealFont
{
    GLuint texId = 0;
    int atlasW = 0, atlasH = 0;
    int lineHeight = 0;
    int ascender = 0;
    RealGlyph glyphs[128];
    bool valid = false;
};
static RealFont g_uiFont;

struct UiChrome
{
    GLuint topL = 0, topR = 0, upL = 0, upR = 0, midL = 0, midR = 0, botL = 0, botR = 0;
    GLuint itemsC = 0, titleC = 0;

    GLuint border3 = 0, flash = 0, flag = 0, north = 0, troop = 0, mask = 0;
    GLuint atte = 0;
    GLuint cpTimer = 0;
    bool valid = false;
};
static UiChrome g_uiChrome;

static const float UI_TITLE_R = 246.0f/255.0f, UI_TITLE_G = 235.0f/255.0f, UI_TITLE_B = 20.0f/255.0f;
static const float UI_SEL_R   = 138.0f/255.0f, UI_SEL_G   = 160.0f/255.0f, UI_SEL_B   = 244.0f/255.0f;
static const float UI_UNSEL_R = 240.0f/255.0f, UI_UNSEL_G = 240.0f/255.0f, UI_UNSEL_B = 240.0f/255.0f;
static const float UI_DIM     = 110.0f/255.0f;
static const float UI_TITLE_A = 0.8f;
static const float UI_TEXT_A  = 0.6f;

GLuint LvlTex(const char* name);
static std::map<std::string, size_t> g_classLowModel;
struct LocalLowBody { std::string path, cls, low; };
static std::vector<LocalLowBody> g_localLowPending;
