extern "C" void R0VShader(const void* code, unsigned size);
#include "pcRedVertexShader.h"

#include "pcRedRenderer.h"
#include "PebbleFL/Common/PblChunk.h"
#include "PebbleFL/Common/PblFile.h"
#include "RedEngineFL/Util/ext/Globals.h"

void pcRedVertexShader::Read(PblFileChunk& chunk)
{
    const int iSize = chunk._pFile->Read32();
    if (iSize)
    {
        char* pcCode = new char[iSize];
        chunk._pFile->ReadData(pcCode, iSize);
        R0VShader(pcCode, (unsigned)iSize);
        RedRenderer::pcGetDevice()->CreateVertexShader((const DWORD*)pcCode, &m_pD3DVertexShader);
        delete[] pcCode;

        static util::VariableSet<util::SingletonAllocator<util::DefaultStaticAllocator> >& s_load =
            util::Globals::GetInstance().GetSet("load");

        static int& s_iVertexShaders = s_load.GetInt("VertexShaders");
        ++s_iVertexShaders;
    }
}

pcRedVertexShader::~pcRedVertexShader()
{
    if (m_pD3DVertexShader)
    {
        m_pD3DVertexShader->Release();
    }
}
