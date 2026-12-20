// soft_dither.h -- the dither tables of soft.ren (soft_dither.cpp,
// 0x10025f20 .. 0x10027b90).
//
// Two classes fill the dither tables in their constructors. Each class
// has only a vtable (a virtual destructor). soft_context.cpp has one
// global object of each class (.bss 0x1005bdf0 and 0x1005bde0, the
// initializer 0x10014ef0). The rasterizer class of rast_draw.cpp has a
// CDitherTables member at +0x3c (0x1000a0f0).
//
// The names are ours: the code does not give them.

#ifndef __SOFT_DITHER_H__
#define __SOFT_DITHER_H__


	#define NUM_DITHER_LEVELS		100		// The entries of a level table.
	#define NUM_DITHER_PATTERNS		12		// The 8x8 run patterns.


	// Fills g_DitherMasks: for each level (0..99) a pointer to an 8x8 bit
	// mask (8 bytes, one byte for each row; .data 0x10037b30 .. 0x10037b87).
	class CDitherTables
	{
	public:

						CDitherTables();			// 0x10026850
		virtual			~CDitherTables();		// 0x10026b60 (vtable .data 0x10037b90)
	};


	// The names CRunTables and InitRuns are ours. icl 3.0 /Qip decides
	// some inline and register-entry choices from the hash of the
	// function names: with these names the destructor is inline in the
	// scalar deleting destructor and InitRuns has no stack entry, as in
	// retail ("CDitherRuns" and "MakeRuns" do not give this).
	// Fills g_DitherRuns: for each level (0..99) a pointer to the run
	// lengths of an 8x8 pattern (g_DitherRunData), and makes the runs.
	class CRunTables
	{
	public:

						CRunTables();			// 0x10026ba0
		virtual			~CRunTables();			// 0x10026ea0 (vtable .data 0x10037ba0)

		void			InitRuns();				// 0x10026eb0
	};


	// The run lengths of one pattern. For each pixel (y*8 + x) of the
	// 8x8 pattern: m_Solid is the number of set pixels from x to the next
	// clear pixel of the row, m_Clear is the number of clear pixels after
	// them.
	struct DitherRun
	{
		unsigned char	m_Solid[64];
		unsigned char	m_Clear[64];
	};


	extern unsigned char	*g_DitherMasks[NUM_DITHER_LEVELS];		// 0x10060660
	extern DitherRun		*g_DitherRuns[NUM_DITHER_LEVELS];		// 0x10060800
	extern DitherRun		g_DitherRunData[NUM_DITHER_PATTERNS];	// 0x10060990

#endif  // __SOFT_DITHER_H__
