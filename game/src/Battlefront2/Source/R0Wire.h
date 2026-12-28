#ifndef R0WIRE_H
#define R0WIRE_H

class NetPktGroup;

struct R0Wire
{
    static bool sOld;
    bool mSaved;
    explicit R0Wire(bool bOld) : mSaved(sOld) { sOld = bOld; }
    ~R0Wire() { sOld = mSaved; }

    static bool HostIsOld();
    static bool PlayerIsOld(int iPlayer);
    static void SetPlayerOld(int iPlayer, bool bOld);
    static void NoteHost(int iAddr, int iPort, bool bOld);
    static void SelectHost(int iAddr, int iPort);
    static bool IsOldJoin(NetPktGroup& group, unsigned int uGuests);

private:
    R0Wire(const R0Wire&);
    R0Wire& operator=(const R0Wire&);
};

void R0WriteGsid(NetPktGroup& group, unsigned __int64 id);
void R0ReadGsid(NetPktGroup& group, unsigned __int64& id);
#endif
