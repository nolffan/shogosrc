// m20_perf.h: the frame-time log of the modern build (docs/MODERN.md,
// M-20). LITHTECH_MODERN only.
//
// When the environment variable LITHTECH_PERFLOG is set, each module that
// includes this header writes one line each second to its own log file
// (Client.exe: perf-client.log, d3d.ren: perf-d3d.log, in the current
// directory): the frames of that second, and for each section the time in
// milliseconds for each frame and the number of calls for each frame.
// When the variable is not set, a section costs one test.
//
// Each module has its own data (M20_DEFINE). Not thread safe: use it
// only on the thread of the frame loop.

#ifndef __M20_PERF_H__
#define __M20_PERF_H__

#ifdef LITHTECH_MODERN

#include <windows.h>
#include <stdio.h>
#include <stdlib.h>

#define M20_MAX_SECTIONS	24

struct M20PerfData
{
	int				m_State;		// 0: not tested, 1: on, 2: off
	FILE			*m_pFile;
	LARGE_INTEGER	m_Freq;
	LARGE_INTEGER	m_LineStart;
	long			m_nFrames;
	LONGLONG		m_Ticks[M20_MAX_SECTIONS];
	long			m_nCalls[M20_MAX_SECTIONS];
	const char		*m_pNames[M20_MAX_SECTIONS];
};

// One module's data: M20_DEFINE in one source file of the module.
extern M20PerfData g_M20Perf;
#define M20_DEFINE()	M20PerfData g_M20Perf

static int M20_IsOn(const char *pFileName)
{
	if (g_M20Perf.m_State == 0)
	{
		g_M20Perf.m_State = 2;
		if (getenv("LITHTECH_PERFLOG") && QueryPerformanceFrequency(&g_M20Perf.m_Freq))
		{
			g_M20Perf.m_pFile = fopen(pFileName, "wt");
			if (g_M20Perf.m_pFile)
			{
				g_M20Perf.m_State = 1;
				QueryPerformanceCounter(&g_M20Perf.m_LineStart);
			}
		}
	}

	return g_M20Perf.m_State == 1;
}

#define M20_ON()	(g_M20Perf.m_State == 1)

static LONGLONG M20_Now()
{
	LARGE_INTEGER now;

	QueryPerformanceCounter(&now);
	return now.QuadPart;
}

static void M20_Add(int id, const char *pName, LONGLONG ticks)
{
	g_M20Perf.m_pNames[id] = pName;
	g_M20Perf.m_Ticks[id] += ticks;
	g_M20Perf.m_nCalls[id]++;
}

// A section: M20_BEGIN(n); ...; M20_END(n, id, "name");
#define M20_BEGIN(var)	LONGLONG var = M20_ON() ? M20_Now() : 0
#define M20_END(var, id, name)	if (M20_ON()) M20_Add(id, name, M20_Now() - var)

// Counts a frame, and writes the line when a second has passed.
static void M20_Frame(const char *pFileName)
{
	LONGLONG now, elapsed;
	double ms, perFrame;
	int i;

	if (!M20_IsOn(pFileName))
		return;

	g_M20Perf.m_nFrames++;
	now = M20_Now();
	elapsed = now - g_M20Perf.m_LineStart.QuadPart;
	if (elapsed < g_M20Perf.m_Freq.QuadPart)
		return;

	ms = (double)elapsed * 1000.0 / (double)g_M20Perf.m_Freq.QuadPart;
	fprintf(g_M20Perf.m_pFile, "fps %.1f frame %.2f ms", g_M20Perf.m_nFrames * 1000.0 / ms, ms / g_M20Perf.m_nFrames);
	for (i=0; i < M20_MAX_SECTIONS; i++)
	{
		if (!g_M20Perf.m_pNames[i])
			continue;

		perFrame = (double)g_M20Perf.m_Ticks[i] * 1000.0 / (double)g_M20Perf.m_Freq.QuadPart / g_M20Perf.m_nFrames;
		fprintf(g_M20Perf.m_pFile, " | %s %.2f x%.1f", g_M20Perf.m_pNames[i], perFrame,
			(double)g_M20Perf.m_nCalls[i] / g_M20Perf.m_nFrames);
		g_M20Perf.m_Ticks[i] = 0;
		g_M20Perf.m_nCalls[i] = 0;
	}

	fprintf(g_M20Perf.m_pFile, "\n");
	fflush(g_M20Perf.m_pFile);
	g_M20Perf.m_nFrames = 0;
	g_M20Perf.m_LineStart.QuadPart = now;
}

#endif  // LITHTECH_MODERN

#endif  // __M20_PERF_H__
