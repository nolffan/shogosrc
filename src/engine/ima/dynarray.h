//------------------------------------------------------------------
//
//	FILE	  : DynArray.h
//
//	PURPOSE	  : Caching dynamic arrays used everywhere.
//
//	CREATED	  : 5/1/96
//
//	NOTES	  : library code: moves to src/lithshared/ later.
//				The StdLith CMoArray of LithTech 1.0, the part of it
//				that cdaudio.dll and ima.dll use (the copy in Blood II's
//				Misc/Dynarray.h is the same generation). No vtable,
//				WORD cache sizes, plain new and delete.
//
//------------------------------------------------------------------


#ifndef __MODYNARRAY_H__
	#define __MODYNARRAY_H__


	// Defines....
	#define CACHE_DEFAULT_SIZE	5
	#define DYNA_TEMPLATE template<class T, class C>


	class DefaultCache
	{
	public:
		WORD	GetCacheSize() const	{return m_CacheSize;}
		void	SetCacheSize(WORD val)	{m_CacheSize = val;}
		WORD	GetWantedCache() const	{return m_WantedCache;}
		void	SetWantedCache(WORD val){m_WantedCache = val;}

	private:		
		WORD	m_CacheSize;
		WORD	m_WantedCache;
	};


	template<class T, class C=DefaultCache>
	class CMoArray
	{
		public:

			// Constructors					
							CMoArray()
							{ 
								Clear();
								Init(); 
							}

			// Destructor
							~CMoArray() { Term(); }

			
			// Member functions
			BOOL			Init(DWORD size = 0, WORD cacheSize = CACHE_DEFAULT_SIZE);
			void			Term() { SetSize(0); }

			BOOL 			Append( const T &toAdd ) { return Insert(m_nElements, toAdd); }
			BOOL 			Insert( DWORD index, const T &toInsert );

			// Number of elements
							operator unsigned long() const { return (unsigned long)m_nElements; }

			// Array-like access.
			T&				operator[]( const DWORD index ) const { return Get(index); }
			
			// Returns FALSE if there isn't enough memory.
			BOOL 			SetSize( DWORD newSize );

			DWORD			GetSize() const { return m_nElements; }

			// Get and set
			T&				Get( DWORD index ) const
			{
				return m_pArray[index];
			}


	private:

			void 	_InitArray( WORD wantedCache );
			void	_DeleteAndDestroyArray();
			T*		_AllocateTArray( DWORD nElements );


	private:

			void	Clear()
			{
				m_pArray = 0;
				m_nElements = 0;
				m_Cache.SetCacheSize(0);
				m_Cache.SetWantedCache(0);
			}

			// Member variables
			
			T		*m_pArray;
			DWORD	m_nElements;

			C		m_Cache;

	};

	
	DYNA_TEMPLATE
	BOOL CMoArray<T, C>::Init( DWORD size, WORD cacheSize )
	{
		Term();
		_InitArray(cacheSize);
		
		return SetSize(size);
	}


	DYNA_TEMPLATE
	BOOL CMoArray<T, C>::Insert( DWORD index, const T &toInsert )
	{
		T		*pNewArray;
		DWORD	newSize, i;

		// Create a new array (possibly).
		newSize = m_nElements + 1;
		
		if( m_Cache.GetCacheSize() == 0 )
		{
			pNewArray = _AllocateTArray( newSize + m_Cache.GetWantedCache() );
			if( !pNewArray )
				return FALSE;

			// Copy the old array into the new one, start inserting at index.
			for( i=0; i < index; i++ )
				pNewArray[i] = m_pArray[i];

			for( i=index; i < m_nElements; i++ )
				pNewArray[i+1] = m_pArray[i];
			
			// Free the old array and set our pointer to the new one
			if( m_pArray )
				_DeleteAndDestroyArray();

			m_Cache.SetCacheSize(m_Cache.GetWantedCache());
			m_pArray = pNewArray;
		}
		else
		{
			for( i=m_nElements; i > index; i-- )
				m_pArray[i] = m_pArray[i-1];
			
			m_Cache.SetCacheSize(m_Cache.GetCacheSize() - 1);
		}

		++m_nElements;		

		// Insert the new item into the array
		m_pArray[index] = toInsert;

		return TRUE;
	}


	DYNA_TEMPLATE
	BOOL CMoArray<T, C>::SetSize( DWORD newSize )
	{
		if( m_pArray )
			_DeleteAndDestroyArray();

		m_nElements = newSize;
		if( newSize > 0 )
		{
			m_pArray = _AllocateTArray( newSize + m_Cache.GetWantedCache() );
			if( !m_pArray )
			{
				m_nElements = 0;
				m_Cache.SetCacheSize(0);
				return FALSE;
			}
			
			m_Cache.SetCacheSize(m_Cache.GetWantedCache());
		}

		return TRUE;
	}


	DYNA_TEMPLATE
	void CMoArray<T, C>::_InitArray( WORD wantedCache )
	{
		m_pArray = NULL;
		m_nElements = 0;

		m_Cache.SetWantedCache(wantedCache);
		m_Cache.SetCacheSize(0);
	}


	DYNA_TEMPLATE
	T *CMoArray<T, C>::_AllocateTArray( DWORD nElements )
	{
		T *tPtr = new T[nElements];

		return tPtr;
	}


	DYNA_TEMPLATE
	void CMoArray<T, C>::_DeleteAndDestroyArray()
	{
		delete [] m_pArray;
		m_pArray = NULL;

		m_Cache.SetCacheSize(0);
	}


#endif
