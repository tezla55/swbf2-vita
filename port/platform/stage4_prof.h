
#ifndef STAGE4_PROF_H
#define STAGE4_PROF_H

enum Stage4ProfId
{

    PH_LUA = 0,
    PH_SOUND,
    PH_INPUT,
    PH_AI,
    PH_ENT,
    PH_HUD,
    PH_RENDER,
    PH_LOCK,
    PH_GUI,
    PH_COUNT,

    PF_SOLDIER = 16,
    PF_FLYER,
    PF_BUILDING,
    PF_COLLISION,
    PF_ANIM,
    PF_AIHIGH,
    PF_AILOW,
    PF_VISION,
    PF_PLAYER,
    PF_POSTSOL,
    PF_DROID,
    PF_POSTDROID,
    PF_DROIDEKA,
    PF_POSTFLYER,
    PF_WALKER,
    PF_HOVER,
    PF_RAYHIT,

    PF_R_POP,
    PF_R_WALK,
    PF_R_FLUSH,
    PF_R_ITEM,
    PF_R_FUNC,
    PF_R_SBE,
    PF_R_SHR,
    PF_R_TERR,

    PF_C_SIMPLE,
    PF_C_GATHER,
    PF_C_TERR,
    PF_C_PAIR,
    PF_C_GRID,
    PF_COUNT
};

#ifdef STAGE4_PROF
extern "C"
{
void Stage4ProfEnter(int id);
void Stage4ProfLeave(int id);
void Stage4ProfCount(int id);
}

struct Stage4ProfScope
{
    int id;
    Stage4ProfScope(int i) : id(i) { Stage4ProfEnter(i); }
    ~Stage4ProfScope() { Stage4ProfLeave(id); }
};

#define S4P_SCOPE(var, id) Stage4ProfScope var(id)
#define S4P_COUNT(id) Stage4ProfCount(id)
#else
struct Stage4ProfScope
{
    Stage4ProfScope(int) {}
};

#define S4P_SCOPE(var, id)
#define S4P_COUNT(id)
#endif

#ifdef STAGE4_PROF
extern "C" int g_r0RProf;
struct Stage4RProfScope
{
    int id;
    Stage4RProfScope(int i) : id(g_r0RProf ? i : -1) { if (id >= 0) Stage4ProfEnter(id); }
    ~Stage4RProfScope() { if (id >= 0) Stage4ProfLeave(id); }
};
#define S4P_RSCOPE(var, id) Stage4RProfScope var(id)
#else
#define S4P_RSCOPE(var, id)
#endif

#endif
