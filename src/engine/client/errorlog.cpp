// errorlog.cpp -- the error log file (src/engine/SPLIT.md, package P5).
// Client.exe 0x421ed0..0x421f87 (3 functions).
//
// If the console variable ErrorLog is set, the console writes each error
// message to a file too. The console variable "errorlogfile" gives the
// name of the file (default "error.log"). The 3.x file is
// runtime/client/src/errorlog.cpp.

// Includes....
#include "bdefs.h"
#include "console.h"


// ------------------------------------------------------------------ //
// Defined in other files (to headers at integration).
// ------------------------------------------------------------------ //

extern long			g_CV_ErrorLog;				// Client 0x48b25c (engine_vars.cpp)
extern long			g_CV_AlwaysFlushLog;		// Client 0x48b260 (engine_vars.cpp)


// ------------------------------------------------------------------ //
// Globals.
// ------------------------------------------------------------------ //

static FILE *g_pErrorLogFile;			// Client 0x48b284


// Client 0x421ed0. The console calls it for each error message.
static void PrintToErrorLog(char *pMsg)
{
	if(g_CV_ErrorLog && g_pErrorLogFile)
	{
		fprintf(g_pErrorLogFile, "- %s\n", pMsg);
		if(g_CV_AlwaysFlushLog)
			fflush(g_pErrorLogFile);
	}
}


// Client 0x421f10. Opens the error log file (if ErrorLog is set) and
// connects the console to it.
void InitErrorLog()
{
	LTCommandVar *pVar;
	char *pFilename;

	pFilename = "error.log";
	pVar = cc_FindConsoleVar(&g_ClientConsoleState, "errorlogfile");
	if(pVar)
		pFilename = pVar->pStringVal;

	if(g_CV_ErrorLog)
		g_pErrorLogFile = fopen(pFilename, "wtc");

	con_SetErrorLog(PrintToErrorLog);
}


// Client 0x421f60. Closes the error log file.
void CloseErrorLog()
{
	if(g_pErrorLogFile)
	{
		fflush(g_pErrorLogFile);
		fclose(g_pErrorLogFile);
		g_pErrorLogFile = NULL;
	}
}
