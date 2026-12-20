//------------------------------------------------------------------
//
//	FILE	  : dhashtable.h
//
//	PURPOSE	  : The hash table of the engine (dhashtable.cpp).
//
//	NOTE	  : Ours. The names are from the LithTech 3.x engine
//              (shared/src/dhashtable.h). dhashtable.cpp: Client
//              0x41d350..0x41d99a, server 0x100088ed..0x10008e0a.
//
//------------------------------------------------------------------

#ifndef __DHASHTABLE_H__
#define __DHASHTABLE_H__


	// The hash types (the index of the code and compare functions).
	#define HASH_2BYTENUMBER	0	// the elements come from a StructBank
	#define HASH_STRING_NOCASE	1
	#define HASH_RAW			2
	#define HASH_FILENAME		3	// no case, and '/' is '\'
	#define NUM_HASH_TYPES		4


	class HHashTable;
	class HHashElement;
	class HHashIterator;


	HHashTable*		hs_CreateHashTable(DDWORD mapSize, int hashType);				// Client 0x41d3a0, server 0x10008926
	void			hs_DestroyHashTable(HHashTable *hTable);						// Client 0x41d640, server 0x10008b52
	DDWORD			hs_GetNumCollisions(HHashTable *hTable);						// not in the images (no caller)
	HHashElement*	hs_AddElement(HHashTable *hTable, void *pKey, DDWORD keyLen);	// Client 0x41d6b0, server 0x10008bb4
	void			hs_RemoveElement(HHashTable *hTable, HHashElement *hElement);	// Client 0x41d7a0, server 0x10008c63
	HHashElement*	hs_FindElement(HHashTable *hTable, void *pKey, DDWORD keyLen);	// Client 0x41d7f0, server 0x10008ca5
	HHashElement*	hs_FindNextElement(HHashTable *hTable, HHashElement *hElement, void *pKey, DDWORD keyLen);	// Client 0x41d870, server 0x10008d0f
	void*			hs_GetElementKey(HHashElement *hElement, DDWORD *pKeyLen);		// Client 0x41d8e0, server 0x10008d68
	void*			hs_GetElementUserData(HHashElement *hElement);					// Client 0x41d900, server 0x10008d83
	void			hs_SetElementUserData(HHashElement *hElement, void *pUser);		// Client 0x41d910, server 0x10008d90
	HHashIterator*	hs_GetFirstElement(HHashTable *hTable);							// Client 0x41d920, server 0x10008da0
	HHashElement*	hs_GetNextElement(HHashIterator *&pIterator);					// Client 0x41d970, server 0x10008de3


#endif  // __DHASHTABLE_H__
