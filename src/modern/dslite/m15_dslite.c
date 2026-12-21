// *********************************************************************** //
//
//  MODULE:   M15_DSLITE (.C)  -- the modern build's dslite.dll
//
//  PURPOSE:  Lets Microsoft's Interactive Music Architecture runtime play
//            its music on Windows NT, 2000 and later, and under Wine and
//            Proton (docs/MODERN.md, M-15).
//
//  THE CAUSE.  The music goes: ima.dll -> IMUSIC25.DLL (the composer) ->
//  MSynth25.dll (the DLS software synthesizer) -> AM18.dll ("AudioMan",
//  the mixer and its output sink). AM18 gets its output from DirectSound,
//  which it loads at run time. It first calls GetVersionExA:
//
//    * Windows 95/98 (dwPlatformId != VER_PLATFORM_WIN32_NT): it loads
//      "dsound.dll", and "dslite.dll" only when dsound.dll is not there;
//    * Windows NT (dwPlatformId == VER_PLATFORM_WIN32_NT): it loads ONLY
//      "dslite.dll" (AM18.dll 0x353e4040, the argument 0 from 0x353e40c0).
//
//  Then it calls GetProcAddress(..., "DirectSoundCreate"). The game does
//  not ship a dslite.dll, and Windows NT and Wine do not have one. Thus,
//  on an NT system, AM18 cannot make its output, MSynth25 releases the
//  synthesizer, and the music is silent. Nothing reports the failure:
//  IMA's engine plays its sections to no output. Wine reports an NT
//  system, so the music is silent under Wine and Proton, in the legacy
//  and in the modern build.
//
//  THE FIX.  This DLL has one export, DirectSoundCreate, which the loader
//  forwards to dsound.dll (m15_dslite.def). The DirectSound of the system
//  (Windows) or Wine's own then gives AM18 its output. No registry value
//  and no change of the reported Windows version is necessary.
//
//  The DLL has no code of its own. This entry point is only there because
//  a DLL must have one; it is built without the C runtime (build/ext.sh).
//
// *********************************************************************** //

int __stdcall DllMainCRTStartup(void *hInstance, unsigned long dwReason, void *pReserved)
{
	(void)hInstance;
	(void)dwReason;
	(void)pReserved;
	return 1;
}
