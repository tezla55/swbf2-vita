
#include "r0_gog.h"
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <unistd.h>
#include "../online/pc/gog_client_id.h"
static void L(const char* s) { printf("  gog: %s\n", s); fflush(stdout); } static void T(const char* t) { printf("  new login token of %d chars\n", (int)strlen(t)); }
int main(int c, char** v)
{
    GogLog = L; GogSaveToken = T; GogInit(GOG_ID, GOG_SECRET); char t[8]; memset(t, v[1][0], 8); GogSignInSteam(t, 8); GogId lob = 0, own = 0; int got = 0, sent = 0;
    for (int i = 0; i < atoi(v[2]) * 50; ++i)
    {
        usleep(20000); GogEvent e;
        while (GogPoll(e))
        {
            printf("event %d id %llx result %d\n", e.type, e.id, e.result); fflush(stdout);
            if (e.type == GOG_SIGNED_IN) GogRequestList();
            if (e.type == GOG_LIST) { for (auto& L : GogLobbies()) { printf("game %llx owner %llx %d/%d joinable %d keys %d\n", L.id, L.owner, L.members, L.maxMembers, L.joinable, (int)L.data.size()); lob = L.id; own = L.owner; } if (lob) GogJoin(lob); }
        }
        if (GogStage() == 6 && i % 25 == 0) { char b[1100]; memset(b, 'x', sizeof b); const int n = i % 100 == 0 ? 1012 : sprintf(b, "CHELLO%d", i); if (GogSend(own, b, n, 2, 0)) ++sent; }
        char b[2048]; GogId f; int n; while ((n = GogRecv(0, b, 2047, &f, true)) >= 0) { b[n] = 0; if (++got < 6) printf("got %d bytes from %llx: %.40s\n", n, f, b); }
    }
    printf("sent %d got %d ping %d\n", sent, got, GogPing(own)); GogLeave(); usleep(600000); GogEvent e; while (GogPoll(e)) printf("event %d\n", e.type); return 0;
}
