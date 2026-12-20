// drawobjects.cpp -- the object module table.
//
// soft.ren 0x100199b0 .. 0x10019a80: 4 functions, 208 bytes.
//
// The object module table (.data 0x100379e0 .. 0x10037aa8, 10 entries of
// 5 functions by object type) and its functions: term, the object queue
// draw 0x100199f0, preframe and init.
//
// Evidence: The sizes are those of d3d.ren drawobjects.cpp
// (TermObjectModules 64, ObjectsPreFrame 32, InitObjectModules 64). The
// table has 10 entries (not 11 as in d3d.ren): the PreFrame loop counts
// 200 bytes, and .data 0x10037ab0 (drawskyobjects.cpp) follows the table
// after the 16-byte alignment.
//
// Related source: d3d.ren drawobjects.cpp; PH drawobjects.cpp
//
// Functions (retail address, size, name):
//   0x100199b0    64  soft_TermObjectModules
//   0x100199f0    48  soft_DrawObjects
//   0x10019a20    32  soft_ObjectsPreFrame
//   0x10019a40    64  soft_InitObjectModules


// Includes...

#include "common_stuff.h"



// Defined in other files (to headers at integration)

struct LTObject;

void	soft_InitModels();							// 0x10010eb0 (soft_model.cpp)
void	soft_TermModels();							// 0x10010db0 (soft_model.cpp)
void	soft_ModelPreFrame();						// 0x10010cc0 (soft_model.cpp)
void	soft_ProcessModel(LTObject *pObject);		// 0x10015e90 (drawmodel.cpp)
void	soft_ProcessWorldModel(LTObject *pObject);	// 0x10021a20 (drawworldmodel.cpp)
void	soft_SpritePreFrame();						// 0x10021850 (drawsprite.cpp)
void	soft_ProcessSprite(LTObject *pObject);		// 0x10021880 (drawsprite.cpp)
void	soft_ProcessLight(LTObject *pObject);		// 0x100059e0 (drawlight.cpp)
void	soft_ParticlePreFrame();					// 0x1001a410 (drawparticles.cpp)
void	soft_ProcessParticles(LTObject *pObject);	// 0x1001a420 (drawparticles.cpp)
void	soft_PolyGridModuleInit();					// 0x1001d750 (drawpolygrid.cpp)
void	soft_PolyGridModuleTerm();					// 0x1001d710 (drawpolygrid.cpp)
void	soft_PolyGridPreFrame();					// 0x1001b120 (drawpolygrid.cpp)
void	soft_ProcessPolyGrid(LTObject *pObject);	// 0x1001b150 (drawpolygrid.cpp)

void	soft_DrawChromakeySprites();				// 0x10021900 (drawsprite.cpp)
void	soft_DrawModels();							// 0x10015f10 (drawmodel.cpp)
void	soft_DrawPolyGrids();						// 0x1001b1d0 (drawpolygrid.cpp)
void	soft_DrawSprites();							// 0x10021990 (drawsprite.cpp)
void	soft_DrawParticleSystems();					// 0x1001a550 (drawparticles.cpp)
void	soft_DrawTranslucentPolyGrids();			// 0x1001d6a0 (drawpolygrid.cpp)



// Defines...

#define NUM_OBJECTTYPES		10



// Structures...

struct ObjectHandler
{
	// One-time module init and term.
	void		(*m_ModuleInit)();
	void		(*m_ModuleTerm)();
	DWORD		m_bModuleInitted;

	// This is called before each frame.
	void		(*m_PreFrameFn)();

	// This is called as objects are tagged visible.
	void		(*m_ProcessObjectFn)(LTObject *pObject);
};



// Globals...

// 0x100379e0: one entry for each object type. soft.ren has no line
// systems and no model PreFrame of the d3d.ren kind.
ObjectHandler g_ObjectHandlers[NUM_OBJECTTYPES] =
{
	// OT_NORMAL
	NULL, NULL, 0, NULL, NULL,
	// OT_MODEL
	soft_InitModels, soft_TermModels, 0, soft_ModelPreFrame, soft_ProcessModel,
	// OT_WORLDMODEL
	NULL, NULL, 0, NULL, soft_ProcessWorldModel,
	// OT_SPRITE
	NULL, NULL, 0, soft_SpritePreFrame, soft_ProcessSprite,
	// OT_LIGHT
	NULL, NULL, 0, NULL, soft_ProcessLight,
	// OT_CAMERA
	NULL, NULL, 0, NULL, NULL,
	// OT_PARTICLESYSTEM
	NULL, NULL, 0, soft_ParticlePreFrame, soft_ProcessParticles,
	// OT_POLYGRID
	soft_PolyGridModuleInit, soft_PolyGridModuleTerm, 0, soft_PolyGridPreFrame, soft_ProcessPolyGrid,
	// OT_LINESYSTEM
	NULL, NULL, 0, NULL, NULL,
	// OT_CONTAINER
	NULL, NULL, 0, NULL, soft_ProcessWorldModel
};



// Functions...

// ----------------------------------------------------------------------- //
//	ROUTINE:	soft_TermObjectModules   [0x100199b0]
// ----------------------------------------------------------------------- //

void soft_TermObjectModules()
{
	unsigned long i;

	for(i=0; i < NUM_OBJECTTYPES; i++)
	{
		if(g_ObjectHandlers[i].m_ModuleTerm && g_ObjectHandlers[i].m_bModuleInitted)
		{
			g_ObjectHandlers[i].m_ModuleTerm();
		}

		g_ObjectHandlers[i].m_bModuleInitted = 0;
	}
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	soft_DrawObjects   [0x100199f0]
//
//	PURPOSE:	Draws the queued objects.
// ----------------------------------------------------------------------- //

void soft_DrawObjects()
{
	soft_DrawChromakeySprites();
	soft_DrawModels();
	soft_DrawPolyGrids();
	soft_DrawSprites();
	soft_DrawParticleSystems();
	soft_DrawTranslucentPolyGrids();
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	soft_ObjectsPreFrame   [0x10019a20]
// ----------------------------------------------------------------------- //

void soft_ObjectsPreFrame()
{
	int i;

	for(i=0; i < NUM_OBJECTTYPES; i++)
	{
		if(g_ObjectHandlers[i].m_PreFrameFn)
			g_ObjectHandlers[i].m_PreFrameFn();
	}
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	soft_InitObjectModules   [0x10019a40]
// ----------------------------------------------------------------------- //

void soft_InitObjectModules()
{
	unsigned long i;

	for(i=0; i < NUM_OBJECTTYPES; i++)
	{
		if(g_ObjectHandlers[i].m_ModuleInit)
			g_ObjectHandlers[i].m_ModuleInit();

		g_ObjectHandlers[i].m_bModuleInitted = 1;
	}
}
