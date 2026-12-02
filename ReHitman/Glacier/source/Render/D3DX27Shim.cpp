#include <Glacier/Render/D3D9.h>
#include <Glacier/ZUniAssert.h>
#include <Windows.h>
#include <cstdio>

//
// Era-correct D3DX shim.
//
// The original game runs its whole shader pipeline through d3dx9_27.dll (the
// original exe imports D3DXCreateEffectCompiler/D3DXCreateEffect from it), and
// the shipped .fx sources only compile with that HLSL front-end: the modern
// d3dx9_43 (June 2010 SDK) rejects them - e.g. error X3017 on the
// out-parameter truncation in Glow00/13.fx.
//
// The dll ships with the original game install and is copied next to the
// executables by the build (GLACIER_D3DX9_27_DLL in the top-level CMakeLists).
// We resolve the entry points at runtime instead of importing them: link.exe
// cannot consume the old dll directly (LNK1107) and lib.exe /def cannot map
// stdcall-decorated references onto undecorated dll exports.
//
// Only the functions actually referenced by the project are defined here.
// D3DXMatrixIdentity is not: d3dx9math.h compiles it inline for C++.

namespace
{
    FARPROC ResolveD3DX27(const char* pszFunction)
    {
        static HMODULE hD3DX27 = ::LoadLibraryA("d3dx9_27.dll");
        ZASSERT(hD3DX27);

        FARPROC pFunction = hD3DX27 ? ::GetProcAddress(hD3DX27, pszFunction) : nullptr;
        ZASSERT(pFunction);
        if (!pFunction)
        {
            printf("D3DX --> Failed to resolve '%s' in d3dx9_27.dll\n", pszFunction);
        }

        return pFunction;
    }
}

HRESULT WINAPI D3DXCheckTextureRequirements(LPDIRECT3DDEVICE9 pDevice, UINT* pWidth, UINT* pHeight, UINT* pNumMipLevels, DWORD Usage, D3DFORMAT* pFormat, D3DPOOL Pool)
{
    using Function_t = HRESULT(WINAPI*)(LPDIRECT3DDEVICE9, UINT*, UINT*, UINT*, DWORD, D3DFORMAT*, D3DPOOL);
    static Function_t pFunction = reinterpret_cast<Function_t>(ResolveD3DX27("D3DXCheckTextureRequirements"));
    return pFunction ? pFunction(pDevice, pWidth, pHeight, pNumMipLevels, Usage, pFormat, Pool) : E_FAIL;
}

HRESULT WINAPI D3DXCompileShader(LPCSTR pSrcData, UINT SrcDataLen, CONST D3DXMACRO* pDefines, LPD3DXINCLUDE pInclude, LPCSTR pFunctionName, LPCSTR pProfile, DWORD Flags, LPD3DXBUFFER* ppShader, LPD3DXBUFFER* ppErrorMsgs, LPD3DXCONSTANTTABLE* ppConstantTable)
{
    using Function_t = HRESULT(WINAPI*)(LPCSTR, UINT, CONST D3DXMACRO*, LPD3DXINCLUDE, LPCSTR, LPCSTR, DWORD, LPD3DXBUFFER*, LPD3DXBUFFER*, LPD3DXCONSTANTTABLE*);
    static Function_t pFunction = reinterpret_cast<Function_t>(ResolveD3DX27("D3DXCompileShader"));
    return pFunction ? pFunction(pSrcData, SrcDataLen, pDefines, pInclude, pFunctionName, pProfile, Flags, ppShader, ppErrorMsgs, ppConstantTable) : E_FAIL;
}

HRESULT WINAPI D3DXCreateEffect(LPDIRECT3DDEVICE9 pDevice, LPCVOID pSrcData, UINT SrcDataLen, CONST D3DXMACRO* pDefines, LPD3DXINCLUDE pInclude, DWORD Flags, LPD3DXEFFECTPOOL pPool, LPD3DXEFFECT* ppEffect, LPD3DXBUFFER* ppCompilationErrors)
{
    using Function_t = HRESULT(WINAPI*)(LPDIRECT3DDEVICE9, LPCVOID, UINT, CONST D3DXMACRO*, LPD3DXINCLUDE, DWORD, LPD3DXEFFECTPOOL, LPD3DXEFFECT*, LPD3DXBUFFER*);
    static Function_t pFunction = reinterpret_cast<Function_t>(ResolveD3DX27("D3DXCreateEffect"));
    return pFunction ? pFunction(pDevice, pSrcData, SrcDataLen, pDefines, pInclude, Flags, pPool, ppEffect, ppCompilationErrors) : E_FAIL;
}

HRESULT WINAPI D3DXCreateEffectCompiler(LPCSTR pSrcData, UINT SrcDataLen, CONST D3DXMACRO* pDefines, LPD3DXINCLUDE pInclude, DWORD Flags, LPD3DXEFFECTCOMPILER* ppCompiler, LPD3DXBUFFER* ppParseErrors)
{
    using Function_t = HRESULT(WINAPI*)(LPCSTR, UINT, CONST D3DXMACRO*, LPD3DXINCLUDE, DWORD, LPD3DXEFFECTCOMPILER*, LPD3DXBUFFER*);
    static Function_t pFunction = reinterpret_cast<Function_t>(ResolveD3DX27("D3DXCreateEffectCompiler"));
    return pFunction ? pFunction(pSrcData, SrcDataLen, pDefines, pInclude, Flags, ppCompiler, ppParseErrors) : E_FAIL;
}

D3DXMATRIX* WINAPI D3DXMatrixLookAtLH(D3DXMATRIX* pOut, CONST D3DXVECTOR3* pEye, CONST D3DXVECTOR3* pAt, CONST D3DXVECTOR3* pUp)
{
    using Function_t = D3DXMATRIX*(WINAPI*)(D3DXMATRIX*, CONST D3DXVECTOR3*, CONST D3DXVECTOR3*, CONST D3DXVECTOR3*);
    static Function_t pFunction = reinterpret_cast<Function_t>(ResolveD3DX27("D3DXMatrixLookAtLH"));
    return pFunction ? pFunction(pOut, pEye, pAt, pUp) : pOut;
}

D3DXMATRIX* WINAPI D3DXMatrixMultiply(D3DXMATRIX* pOut, CONST D3DXMATRIX* pM1, CONST D3DXMATRIX* pM2)
{
    using Function_t = D3DXMATRIX*(WINAPI*)(D3DXMATRIX*, CONST D3DXMATRIX*, CONST D3DXMATRIX*);
    static Function_t pFunction = reinterpret_cast<Function_t>(ResolveD3DX27("D3DXMatrixMultiply"));
    return pFunction ? pFunction(pOut, pM1, pM2) : pOut;
}

D3DXMATRIX* WINAPI D3DXMatrixPerspectiveFovLH(D3DXMATRIX* pOut, FLOAT fovy, FLOAT Aspect, FLOAT zn, FLOAT zf)
{
    using Function_t = D3DXMATRIX*(WINAPI*)(D3DXMATRIX*, FLOAT, FLOAT, FLOAT, FLOAT);
    static Function_t pFunction = reinterpret_cast<Function_t>(ResolveD3DX27("D3DXMatrixPerspectiveFovLH"));
    return pFunction ? pFunction(pOut, fovy, Aspect, zn, zf) : pOut;
}

D3DXMATRIX* WINAPI D3DXMatrixScaling(D3DXMATRIX* pOut, FLOAT sx, FLOAT sy, FLOAT sz)
{
    using Function_t = D3DXMATRIX*(WINAPI*)(D3DXMATRIX*, FLOAT, FLOAT, FLOAT);
    static Function_t pFunction = reinterpret_cast<Function_t>(ResolveD3DX27("D3DXMatrixScaling"));
    return pFunction ? pFunction(pOut, sx, sy, sz) : pOut;
}

D3DXMATRIX* WINAPI D3DXMatrixTranspose(D3DXMATRIX* pOut, CONST D3DXMATRIX* pM)
{
    using Function_t = D3DXMATRIX*(WINAPI*)(D3DXMATRIX*, CONST D3DXMATRIX*);
    static Function_t pFunction = reinterpret_cast<Function_t>(ResolveD3DX27("D3DXMatrixTranspose"));
    return pFunction ? pFunction(pOut, pM) : pOut;
}
