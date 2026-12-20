// fixedarray.h -- a fixed array of elements on the stack (soft.ren).
//
// The constructor does nothing. It is not inline: retail calls it
// (0x10005e50) from drawsky.cpp, drawmodel_tri.cpp (two calls),
// drawpolygrid.cpp, drawsprite.cpp (two calls) and drawworldmodel.cpp.
// Each instance (each T and N) is a COMDAT of its own, and the linker
// folds the identical instances (ICF) into the first one, in drawsky.cpp.
//
// The files with /Qip must not see the definition of the constructor:
// with /Qip, icl puts it inline. Thus this header only declares it, and
// the files without /Qip define the instances (FIXEDARRAY_DEFINE_CTOR):
// drawsky.cpp for ClipVert, drawmodel_tri.cpp for RastVert.

#ifndef __FIXEDARRAY_H__
#define __FIXEDARRAY_H__

	template<class T, int N>
	class CFixedArray
	{
	public:

					CFixedArray(int nElements);

		T			m_Array[N];
	};


	// The definition of the constructor (for the files without /Qip).
	#define FIXEDARRAY_DEFINE_CTOR() \
		template<class T, int N> \
		CFixedArray<T, N>::CFixedArray(int nElements) \
		{ \
		}

#endif  // __FIXEDARRAY_H__
