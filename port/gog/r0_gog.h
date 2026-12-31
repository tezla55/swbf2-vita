
#pragma once
#include <string>
#include <vector>
#include <utility>
typedef unsigned long long GogId;
struct GogLobby { GogId id, owner; int members, maxMembers; bool joinable; std::vector<std::pair<std::string, std::string> > data; };
enum GogEventType { GOG_SIGNED_IN = 1, GOG_SIGN_IN_FAILED, GOG_LIST, GOG_LIST_FAILED, GOG_ENTERED, GOG_JOIN_FAILED, GOG_LEFT, GOG_DATA };
struct GogEvent { int type; GogId id; int result; };
void GogInit(const char* clientId, const char* clientSecret);
void GogSignInSteam(const void* ticket, int n);
void GogSignInRefresh(const char* token);
extern void (*GogSaveToken)(const char* token);
extern void (*GogLog)(const char* line);
bool GogSignedIn();
GogId GogSelf();
void GogRequestList();
std::vector<GogLobby> GogLobbies();
bool GogFindLobby(GogId id, GogLobby& out);
void GogJoin(GogId lobby);
void GogLeave();
bool GogPoll(GogEvent& e);
bool GogSend(GogId user, const void* p, int n, int type, int channel);
int GogRecvSize(int channel);
int GogRecv(int channel, void* p, int cap, GogId* from, bool take);
int GogPing(GogId user);
int GogStage();

extern bool GogTest;
int GogHttp(const char* host, const char* verb, const std::string& path, const std::string& bearer, const std::string& session, const std::string& body, std::string& out);
