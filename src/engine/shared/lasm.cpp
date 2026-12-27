//------------------------------------------------------------------
//
//	FILE	  : lasm.cpp
//
//	PURPOSE	  : LASM: a small stack machine for the console. The
//              console gives it each line that starts with '('
//              (cc_HandleCommand3). A line is a list of tokens in
//              reverse Polish order: numbers, "strings", variables,
//              [console variables] and functions ("+", "printf", ...).
//              "()name params..." starts a function, "end" ends it,
//              "N:" is a label for the jump functions.
//
//	NOTE	  : In both binaries. Client.exe 0x42fe00..0x4314ed,
//              server.dll 0x100116e7..0x100128c4. The survey's name
//              (?lasm.cpp) is ours; no other engine has this code.
//              The names of the functions are ours.
//
//------------------------------------------------------------------

// Includes....
#include "bdefs.h"
#include <ctype.h>
#include "console.h"
#include "dhashtable.h"


// Defined in other files (to headers at integration)

	// de_memory.cpp.
	void*	dalloc_z(unsigned long size);		// Client 0x41b880, server 0x10007ea5


// Defines....

// The opcodes of the code (the index in g_LasmOpFns).
#define LASMOP_CALL			0	// 4 bytes: a LasmFunction*
#define LASMOP_STRING		1	// a string and its 0
#define LASMOP_FLOAT		2	// 4 bytes: a float
#define LASMOP_VAR			3	// 2 bytes: the index of a variable of the frame
#define LASMOP_CONSOLEVAR	4	// 4 bytes: an LTCommandVar*
#define LASMOP_COUNT		5

// The token types of lasm_GetToken.
#define LASMTOKEN_FUNCTION	0	// a function name ("name" or "name()")
#define LASMTOKEN_STRING	2	// "..."
#define LASMTOKEN_NUMBER	3
#define LASMTOKEN_VARIABLE	4
#define LASMTOKEN_CONSOLEVAR	5	// [name]
#define LASMTOKEN_FUNCDEF	6	// ()name
#define LASMTOKEN_END		7	// end
#define LASMTOKEN_LABEL		8	// N:

#define LASM_STACK_SIZE		250	// values
#define LASM_MAX_TOKEN		100


// Structures....

typedef void (*LasmOpFn)();

// The state of the running function. lasm_RunFunction saves and
// restores it as one structure (server 0x10011e2e: four movs).
struct LasmState
{
	LasmFunction	*m_pFunction;	// Client 0x48bdc8, server 0x1004df40
	LasmValue		*m_pFrame;		// Client 0x48bdcc, server 0x1004df44 the variables of the function
	DBYTE			*m_pIP;			// Client 0x48bdd0, server 0x1004df48
	DBYTE			*m_pCodeEnd;	// Client 0x48bdd4, server 0x1004df4c
};

// An item of LasmMachine::m_RunList (lasm_RunList).
struct LasmListItem
{
	DBYTE			m_Unknown_0x0[0xc];
	LasmFunction	*m_pFunction;	// +0x0c (Client 0x43145e)
};


// Prototypes....

static void		lasm_PushFloat(float val);
static float	lasm_PopFloat();
static float	lasm_GetFloat(LasmValue *pValue);
static int		lasm_RunFunction(LasmFunction *pFunc);
static void		lasm_DestroyMachine(LasmMachine *pMachine);
static int		lasm_FreeFunction(LasmMachine *pMachine, LasmFunction *pFunc);


// Globals....

static LasmValue	*g_pLasmStackEnd;		// Client 0x48bdb8, server 0x1004df30
static LasmValue	*g_pLasmSP;				// Client 0x48bdbc, server 0x1004df34
static LasmMachine	*g_pLasmMachine;		// Client 0x48bdc0, server 0x1004df38
static LasmState	g_LasmState;			// Client 0x48bdc8, server 0x1004df40
static LasmValue	*g_pLasmStackBase;		// Client 0x48bdd8, server 0x1004df50


// Pushes a value. The data is read before the stores.
inline void lasm_PushValue(DDWORD type, DDWORD data)
{
	g_pLasmSP->m_Type = type;
	g_pLasmSP->m_Data = data;
	g_pLasmSP++;
}


// ----------------------------------------------------------------------- //
// The opcodes.
// ----------------------------------------------------------------------- //

// LASMOP_CALL. Client 0x42fe00, server 0x100116e7.
static void op_Call()
{
	LasmFunction *pFunc;

	pFunc = *((LasmFunction**)g_LasmState.m_pIP);
	g_LasmState.m_pIP += 4;
	lasm_RunFunction(pFunc);
}


// LASMOP_STRING. Client 0x42fe20, server 0x100116fd.
static void op_PushString()
{
	lasm_PushValue(LASMVAL_STRING, (DDWORD)g_LasmState.m_pIP);

	while(*g_LasmState.m_pIP)
		g_LasmState.m_pIP++;

	g_LasmState.m_pIP++;
}


// LASMOP_FLOAT. Client 0x42fe70, server 0x10011737.
static void op_PushFloat()
{
	lasm_PushFloat(*((float*)g_LasmState.m_pIP));
	g_LasmState.m_pIP += 4;
}


// Client 0x42fe90, server 0x10011750.
static void lasm_PushFloat(float val)
{
	lasm_PushValue(LASMVAL_FLOAT, *((DDWORD*)&val));
}


// LASMOP_VAR. Client 0x42fec0, server 0x1001176f.
static void op_PushVar()
{
	D_WORD index;

	index = *((D_WORD*)g_LasmState.m_pIP);
	g_LasmState.m_pIP += 2;

	lasm_PushValue(LASMVAL_REF, (DDWORD)&g_LasmState.m_pFrame[index]);
}


// LASMOP_CONSOLEVAR. Client 0x42ff10, server 0x100117a7.
static void op_PushConsoleVar()
{
	lasm_PushValue(LASMVAL_CONSOLEVAR, *((DDWORD*)g_LasmState.m_pIP));
	g_LasmState.m_pIP += 4;
}


// ----------------------------------------------------------------------- //
// The built-in functions.
// ----------------------------------------------------------------------- //

// "+". Client 0x42ff50, server 0x100117cf.
static void fn_Add(LasmMachine *pMachine)
{
	float val[2];

	val[1] = lasm_PopFloat();
	val[0] = lasm_PopFloat();
	lasm_PushFloat(val[0] + val[1]);
}


// Client 0x42ff80, server 0x100117f0.
static float lasm_PopFloat()
{
	return lasm_GetFloat(--g_pLasmSP);
}


// The float value of a value. Client 0x42ffa0, server 0x10011804.
static float lasm_GetFloat(LasmValue *pValue)
{
	if(pValue->m_Type == LASMVAL_CONSOLEVAR)
		return pValue->m_pVar->floatVal;
	else if(pValue->m_Type == LASMVAL_FLOAT)
		return pValue->m_Float;
	else if(pValue->m_Type == LASMVAL_STRING)
		return (float)atof(pValue->m_pString);
	else if(pValue->m_Type == LASMVAL_REF)
		return lasm_GetFloat(pValue->m_pRef);
	else
	{
		lasm_RunFunction(pValue->m_pFunction);
		return lasm_PopFloat();
	}
}


// "-" and "cmp". Client 0x42fff0, server 0x10011845.
static void fn_Sub(LasmMachine *pMachine)
{
	float val[2];

	val[1] = lasm_PopFloat();
	val[0] = lasm_PopFloat();
	lasm_PushFloat(val[0] - val[1]);
}


// "*". Client 0x430020, server 0x10011866.
static void fn_Mul(LasmMachine *pMachine)
{
	float val[2];

	val[1] = lasm_PopFloat();
	val[0] = lasm_PopFloat();
	lasm_PushFloat(val[0] * val[1]);
}


// "/". Client 0x430050, server 0x10011887.
static void fn_Div(LasmMachine *pMachine)
{
	float val[2];

	val[1] = lasm_PopFloat();
	val[0] = lasm_PopFloat();
	lasm_PushFloat(val[0] / val[1]);
}


// Copies a value (the value that a reference points to).
// Client 0x430080, server 0x100118a8.
static void lasm_CopyValue(LasmValue *pSrc, LasmValue *pDest)
{
	if(pSrc->m_Type == LASMVAL_REF)
		*pDest = *pSrc->m_pRef;
	else
		*pDest = *pSrc;
}


static int		lasm_Error(LasmMachine *pMachine, char *pMsg, ...);
static LasmValue*	lasm_Pop();


// "=": sets a variable or a console variable. Client 0x4300b0,
// server 0x100118d2.
//
// NEAR (Client.exe only): same size and shape; the registers of the
// two sprintf calls are not the same (eax/edx/ecx order).
static void fn_Assign(LasmMachine *pMachine)
{
	char cmd[256];
	LasmValue *pValue, *pDest;

	pValue = lasm_Pop();
	pDest = lasm_Pop();

	if(pDest->m_Type == LASMVAL_REF)
	{
		lasm_CopyValue(pValue, pDest->m_pRef);
	}
	else if(pDest->m_Type == LASMVAL_CONSOLEVAR)
	{
		if(pValue->m_Type == LASMVAL_STRING)
			sprintf(cmd, "#%s %s", pDest->m_pVar->pVarName, pValue->m_pString);
		else
			sprintf(cmd, "#%s %f", pDest->m_pVar->pVarName, lasm_GetFloat(pValue));

		cc_HandleCommand(pMachine->m_pConsoleState, cmd);
	}
	else
	{
		lasm_Error(g_pLasmMachine, "Error: = operator needs l-value");
		lasm_PushValue(LASMVAL_FLOAT, 0);
		return;
	}

	lasm_PushValue(pDest->m_Type, pDest->m_Data);
}


// Prints an error in red. Client 0x4301a0, server 0x100119a6.
static int lasm_Error(LasmMachine *pMachine, char *pMsg, ...)
{
	va_list marker;
	char msg[256];

	if(pMachine->PrintStringColor)
	{
		va_start(marker, pMsg);
#ifdef LITHTECH_MODERN
		_vsnprintf(msg, sizeof(msg) - 1, pMsg, marker);	// M-B52
		msg[sizeof(msg) - 1] = 0;
#else
		vsprintf(msg, pMsg, marker);
#endif
		va_end(marker);

#ifdef LITHTECH_MODERN
		pMachine->PrintStringColor(255, 0, 0, "%s", msg);	// M-B52
#else
		pMachine->PrintStringColor(255, 0, 0, msg);
#endif
	}

	return 0;
}


// Client 0x4301f0, server 0x100119e7.
static LasmValue* lasm_Pop()
{
	return --g_pLasmSP;
}


// "^". Client 0x430200, server 0x100119f4.
static void fn_Pow(LasmMachine *pMachine)
{
	float val[2];

	val[1] = lasm_PopFloat();
	val[0] = lasm_PopFloat();
	lasm_PushFloat((float)pow(val[0], val[1]));
}


// Goes to a label of the running function (a macro: the server
// expands it into each jump function too).
#define LASM_JUMP(label) \
	{\
		int offset;\
		if((label) < LASM_MAX_LABELS && (offset = g_LasmState.m_pFunction->m_Labels[label]) != -1)\
		{\
			g_LasmState.m_pIP = g_LasmState.m_pFunction->m_pCode + offset;\
		}\
		else\
		{\
			lasm_Error(g_pLasmMachine, "Error: invalid jump label (%d)", (label));\
			g_LasmState.m_pIP = g_LasmState.m_pCodeEnd;\
		}\
	}


// The jump functions: "value label jxx". The label is on the top of
// the stack.

// "jnz". Client 0x430230, server 0x10011a2a.
static void fn_Jnz(LasmMachine *pMachine)
{
	D_WORD label;

	label = (D_WORD)lasm_PopFloat();
	if(lasm_PopFloat() != 0.0f)
		LASM_JUMP(label);
}


// "jz" and "je". Client 0x4302a0, server 0x10011a88.
static void fn_Jz(LasmMachine *pMachine)
{
	D_WORD label;

	label = (D_WORD)lasm_PopFloat();
	if(lasm_PopFloat() == 0.0f)
		LASM_JUMP(label);
}


// "jg". Client 0x430310, server 0x10011ae6.
static void fn_Jg(LasmMachine *pMachine)
{
	D_WORD label;

	label = (D_WORD)lasm_PopFloat();
	if(lasm_PopFloat() > 0.0f)
		LASM_JUMP(label);
}


// "jge". Client 0x430380, server 0x10011b44.
static void fn_Jge(LasmMachine *pMachine)
{
	D_WORD label;

	label = (D_WORD)lasm_PopFloat();
	if(lasm_PopFloat() >= 0.0f)
		LASM_JUMP(label);
}


// "jl". Client 0x4303f0, server 0x10011ba2.
static void fn_Jl(LasmMachine *pMachine)
{
	D_WORD label;

	label = (D_WORD)lasm_PopFloat();
	if(lasm_PopFloat() < 0.0f)
		LASM_JUMP(label);
}


// "jle". Client 0x430460, server 0x10011c00.
static void fn_Jle(LasmMachine *pMachine)
{
	D_WORD label;

	label = (D_WORD)lasm_PopFloat();
	if(lasm_PopFloat() <= 0.0f)
		LASM_JUMP(label);
}


// "printf": a format string and its values (%d, %f, %s), or one
// number. Client 0x4304d0, server 0x10011c5e.
//
// RETAIL BUG: the text goes to ConsolePrint as its format string. A
// '%' in a string value (or "%%" in the format) gets a second
// formatting with no arguments.
static void fn_Printf(LasmMachine *pMachine)
{
#ifdef LITHTECH_MODERN
	// M-B52: a token has less than LASM_MAX_TOKEN characters. Thus the
	// format has less than LASM_MAX_TOKEN / 2 values, and each value is a
	// number or a token.
	char msg[LASM_MAX_TOKEN * LASM_MAX_TOKEN];
	char *pOut, *pIn;
#else
	char msg[256];
	char *pOut, *pIn;
#endif
	DDWORD nArgs, iArg;
	LasmValue *pFormat;
	float val;

	pFormat = g_pLasmSP - 1;
	if(pFormat->m_Type == LASMVAL_STRING)
	{
		// Count the arguments.
		nArgs = 0;
		for(pIn=pFormat->m_pString; *pIn; pIn++)
		{
			if(pIn[0] == '%' && (pIn[1] == 'd' || pIn[1] == 'f' || pIn[1] == 's'))
				nArgs++;
		}

		g_pLasmSP += -1 - (int)nArgs;

		pOut = msg;
		iArg = 0;
		pIn = pFormat->m_pString;
		while(*pIn)
		{
			if(*pIn == '%')
			{
				if(pIn[1] == 'd')
				{
					sprintf(pOut, "%d", (int)lasm_GetFloat(&g_pLasmSP[iArg]));
					pOut += strlen(pOut);
					iArg++;
					pIn += 2;
				}
				else if(pIn[1] == 'f')
				{
					sprintf(pOut, "%.3f", lasm_GetFloat(&g_pLasmSP[iArg]));
					pOut += strlen(pOut);
					iArg++;
					pIn += 2;
				}
				else if(pIn[1] == 's')
				{
					if(g_pLasmSP[iArg].m_Type == LASMVAL_STRING)
					{
						sprintf(pOut, "%s", g_pLasmSP[iArg].m_pString);
						pOut += strlen(pOut);
					}
					iArg++;
					pIn += 2;
				}
				else if(pIn[1] == '%')
				{
					*pOut++ = '%';
					pIn += 2;
				}
				else
				{
					*pOut++ = '%';
					pIn++;
				}
			}
			else
			{
				*pOut++ = *pIn++;
			}
		}

		*pOut = 0;

		if(pMachine->ConsolePrint)
#ifdef LITHTECH_MODERN
			pMachine->ConsolePrint("%s", msg);	// M-B52
#else
			pMachine->ConsolePrint(msg);
#endif
	}
	else
	{
		val = lasm_GetFloat(pFormat);
		g_pLasmSP--;

		if(pMachine->ConsolePrint)
			pMachine->ConsolePrint("%.3f", val);
	}
}


// "return": the return value goes into the first variable of the
// frame, and the function stops. Client 0x430680, server 0x10011db4.
static void fn_Return(LasmMachine *pMachine)
{
	LasmValue *pValue;

	pValue = g_pLasmSP - 1;
	if(pValue->m_Type == LASMVAL_REF)
		*g_LasmState.m_pFrame = *pValue->m_pRef;
	else
		*g_LasmState.m_pFrame = *pValue;

	g_LasmState.m_pIP = g_LasmState.m_pCodeEnd;
	g_pLasmSP = g_LasmState.m_pFrame + 1;
}


// The opcode functions (Client 0x4837d0, server 0x10047938).
static LasmOpFn g_LasmOpFns[LASMOP_COUNT] =
{
	op_Call,
	op_PushString,
	op_PushFloat,
	op_PushVar,
	op_PushConsoleVar
};

// The characters of a token, with the letters and digits (Client
// 0x4837e4, server 0x1004794c).
static char g_LasmTokenChars[] = "[]+-/*^=.";


// ----------------------------------------------------------------------- //
// Runs a function. The parameters are on the stack. Not 0: a bad opcode.
// Client 0x4306e0, server 0x10011df6.
// ----------------------------------------------------------------------- //

static int lasm_RunFunction(LasmFunction *pFunc)
{
	LasmState saveState;
	DBYTE op;

	if(pFunc->m_Fn)
	{
		pFunc->m_Fn(g_pLasmMachine);
		return 0;
	}

	if(pFunc->m_CodeLen)
	{
		saveState = g_LasmState;

		g_LasmState.m_pFrame = g_pLasmSP - pFunc->m_nParams;
		g_pLasmSP += pFunc->m_nVars - pFunc->m_nParams;
		g_LasmState.m_pFunction = pFunc;
		g_LasmState.m_pIP = pFunc->m_pCode;
		g_LasmState.m_pCodeEnd = pFunc->m_pCode + pFunc->m_CodeLen;

		while(g_LasmState.m_pIP < g_LasmState.m_pCodeEnd)
		{
			op = *g_LasmState.m_pIP++;

			// RETAIL BUG: this return does not restore the state of the
			// caller.
#ifdef LITHTECH_MODERN
			if(op >= LASMOP_COUNT)
			{
				g_LasmState = saveState;	// M-B52
				return 1;
			}
#else
			if(op >= LASMOP_COUNT)
				return 1;
#endif

			g_LasmOpFns[op]();
		}

		g_LasmState = saveState;
	}

	return 0;
}


static int			lasm_AddFunction(LasmMachine *pMachine, char *pName, LasmFn fn, DDWORD type);
static int			lasm_Execute(LasmMachine *pMachine, char *pLine);
static int			lasm_AddCFunction(LasmMachine *pMachine, char *pName, LasmFn fn);
static int			lasm_RunList(LasmMachine *pMachine);


// ----------------------------------------------------------------------- //
// Makes the machine. Not 0 if it fails. concommand.cpp calls it.
// Client 0x4307e0, server 0x10011eae.
// ----------------------------------------------------------------------- //

int lasm_CreateMachine(LasmMachine **ppMachine)
{
	LasmMachine *pMachine;

	pMachine = (LasmMachine*)dalloc_z(sizeof(LasmMachine));
	if(!pMachine)
		return 1;

	pMachine->m_hFunctions = hs_CreateHashTable(500, HASH_RAW);
	if(!pMachine->m_hFunctions)
	{
		lasm_DestroyMachine(pMachine);
		return 1;
	}

	pMachine->m_StackSize = LASM_STACK_SIZE;
	pMachine->m_pStack = (LasmValue*)dalloc_z(LASM_STACK_SIZE * sizeof(LasmValue));
	if(!pMachine->m_pStack)
	{
		lasm_DestroyMachine(pMachine);
		return 1;
	}

	pMachine->Execute = lasm_Execute;
	pMachine->AddFunction = lasm_AddCFunction;
	pMachine->RunList = lasm_RunList;
	pMachine->m_bDefiningFunction = FALSE;

	lasm_AddFunction(pMachine, "+", fn_Add, LASMFN_BUILTIN);
	lasm_AddFunction(pMachine, "-", fn_Sub, LASMFN_BUILTIN);
	lasm_AddFunction(pMachine, "*", fn_Mul, LASMFN_BUILTIN);
	lasm_AddFunction(pMachine, "/", fn_Div, LASMFN_BUILTIN);
	lasm_AddFunction(pMachine, "=", fn_Assign, LASMFN_BUILTIN);
	lasm_AddFunction(pMachine, "^", fn_Pow, LASMFN_BUILTIN);
	lasm_AddFunction(pMachine, "printf", fn_Printf, LASMFN_BUILTIN);
	lasm_AddFunction(pMachine, "return", fn_Return, LASMFN_BUILTIN);
	lasm_AddFunction(pMachine, "cmp", fn_Sub, LASMFN_BUILTIN);
	lasm_AddFunction(pMachine, "jnz", fn_Jnz, LASMFN_BUILTIN);
	lasm_AddFunction(pMachine, "jz", fn_Jz, LASMFN_BUILTIN);
	lasm_AddFunction(pMachine, "jg", fn_Jg, LASMFN_BUILTIN);
	lasm_AddFunction(pMachine, "jge", fn_Jge, LASMFN_BUILTIN);
	lasm_AddFunction(pMachine, "jl", fn_Jl, LASMFN_BUILTIN);
	lasm_AddFunction(pMachine, "jle", fn_Jle, LASMFN_BUILTIN);
	lasm_AddFunction(pMachine, "je", fn_Jz, LASMFN_BUILTIN);

	*ppMachine = pMachine;
	return 0;
}


static LasmFunction*	lasm_FindFunction(LasmMachine *pMachine, char *pName);
static LasmFunction*	lasm_AllocFunction();


// ----------------------------------------------------------------------- //
// Adds (or replaces) a function. Not 0: a built-in function has the
// name. Client 0x4309a0, server 0x10012039.
// ----------------------------------------------------------------------- //

static int lasm_AddFunction(LasmMachine *pMachine, char *pName, LasmFn fn, DDWORD type)
{
	LasmFunction *pFunc;

	pFunc = lasm_FindFunction(pMachine, pName);
	if(pFunc)
	{
		if(pFunc->m_Type == LASMFN_BUILTIN)
			return 1;

		hs_RemoveElement(pMachine->m_hFunctions, pFunc->m_hElement);
		pFunc->m_hElement = DNULL;
	}
	else
	{
		pFunc = lasm_AllocFunction();
	}

	pFunc->m_Type = type;
	pFunc->m_Fn = fn;
	pFunc->m_hElement = hs_AddElement(pMachine->m_hFunctions, pName, strlen(pName)+1);
	hs_SetElementUserData(pFunc->m_hElement, pFunc);
	return 0;
}


// Client 0x430a30, server 0x100120a6.
static LasmFunction* lasm_FindFunction(LasmMachine *pMachine, char *pName)
{
	HHashElement *hElement;

	hElement = hs_FindElement(pMachine->m_hFunctions, pName, strlen(pName)+1);
	if(hElement)
		return (LasmFunction*)hs_GetElementUserData(hElement);

	return DNULL;
}


// Client 0x430a70, server 0x100120d3.
static LasmFunction* lasm_AllocFunction()
{
	LasmFunction *pFunc;

	pFunc = (LasmFunction*)dalloc_z(sizeof(LasmFunction));
	memset(pFunc->m_Labels, 0xFF, sizeof(pFunc->m_Labels));
	return pFunc;
}


// LasmMachine::AddFunction. Client 0x430a90, server 0x100120f4.
static int lasm_AddCFunction(LasmMachine *pMachine, char *pName, LasmFn fn)
{
	return lasm_AddFunction(pMachine, pName, fn, LASMFN_C);
}


static DRESULT	lasm_GetToken(LasmMachine *pMachine, char **ppLine, char *pToken, DDWORD *pType);
static int		lasm_Reset(LasmMachine *pMachine);
static int		lasm_ClearFunction(LasmMachine *pMachine, LasmFunction *pFunc);
static int		lasm_AddVar(LasmMachine *pMachine, LasmFunction *pFunc, char *pName);
static DRESULT	lasm_FindVar(LasmFunction *pFunc, char *pName, D_WORD *pIndex);
static int		lasm_EmitCode(LasmMachine *pMachine, DBYTE op, void *pData, DDWORD len);


// ----------------------------------------------------------------------- //
// LasmMachine::Execute: compiles one line into m_CurFunction and runs
// it (or adds the line to the function that is defined). Not 0 on an
// error. Client 0x430ab0, server 0x1001210b.
//
// NEAR (server.dll only): same shape, 5 bytes larger. The compiler
// puts pMachine in ebx (retail: esi) and the constants 1 and 4 in
// esi and edi (retail: edi and ebx).
// ----------------------------------------------------------------------- //

static int lasm_Execute(LasmMachine *pMachine, char *pLine)
{
	char *pCur;
	DDWORD type;
	D_WORD varIndex;
	LTCommandVar *pVar;
	float fVal;
	LasmFunction *pFunc;
	D_WORD label;
	char token[LASM_MAX_TOKEN];
	char cmd[112];

	pCur = pLine;
	while(lasm_GetToken(pMachine, &pCur, token, &type) == DE_OK)
	{
		switch(type)
		{
			case LASMTOKEN_LABEL:
			{
				if(pMachine->m_bDefiningFunction != TRUE)
				{
					lasm_Error(pMachine, "Error: Labels only valid inside functions");
					return 1;
				}

				label = (D_WORD)atoi(token);
				if(label >= LASM_MAX_LABELS)
				{
					lasm_Error(pMachine, "Error: Can't have more than %d labels", LASM_MAX_LABELS);
					return 1;
				}

				if(pMachine->m_CurFunction.m_Labels[label] != -1)
				{
					lasm_Error(pMachine, "Error: Label redefinition (%d)", label);
					return 1;
				}

				pMachine->m_CurFunction.m_Labels[label] = pMachine->m_CurFunction.m_CodeLen;
			}
			break;

			case LASMTOKEN_FUNCTION:
			{
				pFunc = lasm_FindFunction(pMachine, token);
				if(!pFunc)
				{
					lasm_Error(pMachine, "Error: Function %s does not exist", token);
					return 1;
				}

				lasm_EmitCode(pMachine, LASMOP_CALL, &pFunc, 4);
			}
			break;

			case LASMTOKEN_STRING:
			{
				lasm_EmitCode(pMachine, LASMOP_STRING, token, strlen(token)+1);
			}
			break;

			case LASMTOKEN_NUMBER:
			{
				fVal = (float)atof(token);
				lasm_EmitCode(pMachine, LASMOP_FLOAT, &fVal, 4);
			}
			break;

			case LASMTOKEN_VARIABLE:
			{
				pFunc = &pMachine->m_CurFunction;
				if(lasm_FindVar(pFunc, token, &varIndex) != DE_OK)
				{
					varIndex = (D_WORD)pFunc->m_nVars;
					lasm_AddVar(pMachine, pFunc, token);
				}

				lasm_EmitCode(pMachine, LASMOP_VAR, &varIndex, 2);
			}
			break;

			case LASMTOKEN_CONSOLEVAR:
			{
				pVar = cc_FindConsoleVar(pMachine->m_pConsoleState, token);
				if(!pVar)
				{
					// Make the variable.
					sprintf(cmd, "#%s 0", token);
					cc_HandleCommand(pMachine->m_pConsoleState, cmd);

					pVar = cc_FindConsoleVar(pMachine->m_pConsoleState, token);
					if(!pVar)
					{
						lasm_Error(pMachine, "Error: unable to setup console variable '%s'", token);
						return 1;
					}
				}

				lasm_EmitCode(pMachine, LASMOP_CONSOLEVAR, &pVar, 4);
			}
			break;

			case LASMTOKEN_FUNCDEF:
			{
				if(pMachine->m_bDefiningFunction == TRUE)
				{
					lasm_Error(pMachine, "Error: Already defining a function");
					return 1;
				}

				pFunc = &pMachine->m_CurFunction;
				lasm_ClearFunction(pMachine, pFunc);
				strncpy(pMachine->m_FunctionName, token, LASM_MAX_TOKEN-1);

				// The rest of the line is the parameters.
				while(lasm_GetToken(pMachine, &pCur, token, &type) == DE_OK)
				{
					lasm_AddVar(pMachine, pFunc, token);
					pFunc->m_nParams = pFunc->m_nVars;
				}

				pMachine->m_bDefiningFunction = TRUE;
			}
			break;

			case LASMTOKEN_END:
			{
				if(pMachine->m_bDefiningFunction == TRUE)
				{
					pFunc = lasm_FindFunction(pMachine, pMachine->m_FunctionName);
					if(pFunc)
						lasm_ClearFunction(pMachine, pFunc);
					else
						pFunc = lasm_AllocFunction();

					*pFunc = pMachine->m_CurFunction;
					memset(&pMachine->m_CurFunction, 0, sizeof(pMachine->m_CurFunction));

					pFunc->m_hElement = hs_AddElement(pMachine->m_hFunctions, pMachine->m_FunctionName,
						strlen(pMachine->m_FunctionName)+1);
					hs_SetElementUserData(pFunc->m_hElement, pFunc);
					pFunc->m_Type = LASMFN_SCRIPT;

					pMachine->m_bDefiningFunction = FALSE;
					return 0;
				}
				else
				{
					lasm_Error(pMachine, "Error: no current function to 'end'");
					return 1;
				}
			}
		}
	}

	// Run the line.
	if(pMachine->m_bDefiningFunction != TRUE)
	{
		if(lasm_Reset(pMachine) == 0)
			lasm_RunFunction(&pMachine->m_CurFunction);

		lasm_ClearFunction(pMachine, &pMachine->m_CurFunction);
	}

	return 0;
}


// Sets up the stack for a run. Client 0x430ef0, server 0x10012444.
static int lasm_Reset(LasmMachine *pMachine)
{
	g_pLasmMachine = pMachine;
	g_pLasmStackBase = pMachine->m_pStack;
	g_pLasmStackEnd = g_pLasmStackBase + pMachine->m_StackSize;
	g_LasmState.m_pFrame = g_pLasmStackBase;
	g_pLasmSP = g_pLasmStackBase;
	return 0;
}


// Frees the data of a function and clears it. Client 0x430f20,
// server 0x1001246f.
//
// RETAIL BUG: it frees only the first m_nParams names. The names of the
// local variables leak.
static int lasm_ClearFunction(LasmMachine *pMachine, LasmFunction *pFunc)
{
	DDWORD i;

	hs_RemoveElement(pMachine->m_hFunctions, pFunc->m_hElement);

#ifdef LITHTECH_MODERN
	// M-B52: the parameters are the first of the variables.
	for(i=0; i < pFunc->m_nVars; i++)
		dfree(pFunc->m_pVarNames[i]);
#else
	for(i=0; i < pFunc->m_nParams; i++)
		dfree(pFunc->m_pVarNames[i]);
#endif

	dfree(pFunc->m_pVarNames);
	dfree(pFunc->m_pCode);

	memset(pFunc, 0, sizeof(LasmFunction));
	memset(pFunc->m_Labels, 0xFF, sizeof(pFunc->m_Labels));
	return 0;
}


// Client 0x430f90, server 0x100124d1.
static int lasm_AddVar(LasmMachine *pMachine, LasmFunction *pFunc, char *pName)
{
	char **pNewNames;

	pNewNames = (char**)dalloc(sizeof(char*) * (pFunc->m_nVars + 1));
	memcpy(pNewNames, pFunc->m_pVarNames, sizeof(char*) * pFunc->m_nVars);

	pNewNames[pFunc->m_nVars] = (char*)dalloc(strlen(pName)+1);
	strcpy(pNewNames[pFunc->m_nVars], pName);

	dfree(pFunc->m_pVarNames);
	pFunc->m_nVars++;
	pFunc->m_pVarNames = pNewNames;
	return 0;
}


// Client 0x431020, server 0x10012534.
static DRESULT lasm_FindVar(LasmFunction *pFunc, char *pName, D_WORD *pIndex)
{
	DDWORD i;

	for(i=0; i < pFunc->m_nVars; i++)
	{
		if(strcmp(pFunc->m_pVarNames[i], pName) == 0)
		{
			*pIndex = (D_WORD)i;
			return DE_OK;
		}
	}

	return DE_NOTFOUND;
}


// Adds an opcode and its data to m_CurFunction. Client 0x431090,
// server 0x1001256d.
static int lasm_EmitCode(LasmMachine *pMachine, DBYTE op, void *pData, DDWORD len)
{
	LasmFunction *pFunc;
	DBYTE *pNewCode;

	pFunc = &pMachine->m_CurFunction;
	pNewCode = (DBYTE*)dalloc(pFunc->m_CodeLen + len + 1);
	memcpy(pNewCode, pFunc->m_pCode, pFunc->m_CodeLen);
	memcpy(&pNewCode[pFunc->m_CodeLen], &op, 1);
	memcpy(&pNewCode[pFunc->m_CodeLen + 1], pData, len);

	dfree(pFunc->m_pCode);
	pFunc->m_CodeLen += len + 1;
	pFunc->m_pCode = pNewCode;
	return 0;
}


static int lasm_SkipChar(char **ppLine, char c);


// Is c a character of a token? Server 0x100127ee; Client.exe expands
// it into lasm_GetToken.
inline BOOL lasm_IsTokenChar(char c)
{
	DDWORD i;

	if(isalnum(c))
		return TRUE;

	for(i=0; i < sizeof(g_LasmTokenChars)-1; i++)
	{
		if(g_LasmTokenChars[i] == c)
			return TRUE;
	}

	return FALSE;
}


// ----------------------------------------------------------------------- //
// Reads the next token of the line. DE_NOTFOUND: no more tokens.
// Client 0x431130, server 0x100125d2.
// ----------------------------------------------------------------------- //

static DRESULT lasm_GetToken(LasmMachine *pMachine, char **ppLine, char *pToken, DDWORD *pType)
{
	char *pCur, *pOut;
	LasmFunction *pFunc;

	pCur = *ppLine;
	if(lasm_SkipChar(&pCur, ' '))
		return DE_NOTFOUND;

	// "()name": a function definition.
	if(pCur[0] == '(' && pCur[1] == ')')
	{
		pCur += 2;

		pOut = pToken;
		while(lasm_IsTokenChar(*pCur) && (pOut - pToken) < LASM_MAX_TOKEN-1)
			*pOut++ = *pCur++;

		*pOut = 0;
		*pType = LASMTOKEN_FUNCDEF;
		*ppLine = pCur;
		return pToken[0] ? DE_OK : DE_NOTFOUND;
	}

	if(lasm_SkipChar(&pCur, '('))
		return DE_NOTFOUND;

	if(lasm_SkipChar(&pCur, ')'))
		return DE_NOTFOUND;

	if(lasm_SkipChar(&pCur, ' '))
		return DE_NOTFOUND;

	// A string.
	if(*pCur == '"')
	{
		pCur++;
		pOut = pToken;
		while(*pCur != 0 && *pCur != '\n')
		{
			if(*pCur == '"')
			{
				pCur++;
				break;
			}

#ifdef LITHTECH_MODERN
			// M-B52: the end of a string that is too long goes away.
			if((pOut - pToken) < LASM_MAX_TOKEN-1)
				*pOut++ = *pCur;

			pCur++;
		}

		*ppLine = pCur;
#else
			*pOut++ = *pCur++;
		}

		*ppLine = pCur;
#endif
		*pOut = 0;
		*pType = LASMTOKEN_STRING;
		return DE_OK;
	}

	pOut = pToken;
	while(lasm_IsTokenChar(*pCur) && (pOut - pToken) < LASM_MAX_TOKEN-1)
		*pOut++ = *pCur++;

	*pOut = 0;
	if(pToken[0])
	{
		*ppLine = pCur;

		// "name()": a function call.
		if(pCur[0] == '(' && pCur[1] == ')')
		{
			*ppLine = pCur + 2;
			*pType = LASMTOKEN_FUNCTION;
			return DE_OK;
		}

		if(strcmp(pToken, "end") == 0)
		{
			*pType = LASMTOKEN_END;
			return DE_OK;
		}

		// A number, or a label ("N:").
		if((pToken[0] >= '0' && pToken[0] <= '9') || pToken[0] == '.' ||
			(pToken[0] == '-' && ((pToken[1] >= '0' && pToken[1] <= '9') || pToken[1] == '.')))
		{
			if(*pCur == ':')
			{
				*pType = LASMTOKEN_LABEL;
				return DE_OK;
			}

			*pType = LASMTOKEN_NUMBER;
			return DE_OK;
		}

		// "[name]": a console variable.
		if(pToken[0] == '[')
		{
			if(pToken[strlen(pToken)-1] == ']')
				pToken[strlen(pToken)-1] = 0;

			memmove(pToken, pToken+1, strlen(pToken));
			*pType = LASMTOKEN_CONSOLEVAR;
			return DE_OK;
		}

		// A built-in function, or a variable.
		pFunc = lasm_FindFunction(pMachine, pToken);
		if(pFunc && pFunc->m_Type == LASMFN_BUILTIN)
		{
			*pType = LASMTOKEN_FUNCTION;
			return DE_OK;
		}

		*pType = LASMTOKEN_VARIABLE;
		return DE_OK;
	}

	return DE_NOTFOUND;
}


// Moves *ppLine past the characters c. Not 0: the line ends there.
// Client 0x431410, server 0x10012818.
static int lasm_SkipChar(char **ppLine, char c)
{
	char *pCur;

	pCur = *ppLine;
	while(*pCur == c)
		pCur++;

	if(*pCur == 0)
		return TRUE;

	*ppLine = pCur;
	return FALSE;
}


// LasmMachine::RunList. Client 0x431440, server 0x10012837.
static int lasm_RunList(LasmMachine *pMachine)
{
	DLink *pCur, *pNext;
	LasmListItem *pItem;

	pCur = pMachine->m_RunList.m_pNext;
	while(pCur != &pMachine->m_RunList)
	{
		pNext = pCur->m_pNext;
		pItem = (LasmListItem*)pCur->m_pData;

		lasm_Reset(pMachine);
		lasm_RunFunction(pItem->m_pFunction);

		pCur = pNext;
	}

	return 0;
}


// Client 0x431480, server 0x1001286c.
//
// RETAIL BUG: it frees the functions, but not the hash table, the stack
// and the machine.
static void lasm_DestroyMachine(LasmMachine *pMachine)
{
	HHashIterator *pIterator;
	HHashElement *hElement;

#ifdef LITHTECH_MODERN
	// M-B52.
	if(pMachine && !pMachine->m_hFunctions)
	{
		dfree(pMachine);
		return;
	}

#endif
	if(pMachine)
	{
		pIterator = hs_GetFirstElement(pMachine->m_hFunctions);
		while(pIterator)
		{
			hElement = hs_GetNextElement(pIterator);
			lasm_FreeFunction(pMachine, (LasmFunction*)hs_GetElementUserData(hElement));
		}
#ifdef LITHTECH_MODERN

		// M-B52.
		hs_DestroyHashTable(pMachine->m_hFunctions);
		if(pMachine->m_pStack)
			dfree(pMachine->m_pStack);

		dfree(pMachine);
#endif
	}
}


// Client 0x4314d0, server 0x100128a9.
static int lasm_FreeFunction(LasmMachine *pMachine, LasmFunction *pFunc)
{
	lasm_ClearFunction(pMachine, pFunc);
	dfree(pFunc);
	return 0;
}
