// rast_spans.h -- the gradient and edge classes of the polygon rasterizer
// (rast_spans1.cpp 0x10007730 .. 0x10008080, rast_spans2.cpp 0x100096a0
// .. 0x1000a0b0).
//
// The code is that of Chris Hecker's perspective texture mappers (Game
// Developer, 1995-96): "gradients" and "edge" with Ceil28_4 and
// FloorDivMod. The vertex positions are 28.4 fixed point. The class names
// are ours: the code does not give them. Each class has a vtable with one
// entry (the scalar deleting destructor).
//
// Do not change the layouts: rast_draw.cpp uses them.

#ifndef __RAST_SPANS_H__
#define __RAST_SPANS_H__


	// A vertex of the rasterizer (0x1c bytes). X and Y are 28.4 fixed
	// point.
	struct SpanVert
	{
		long		X;					// 0x00
		long		Y;					// 0x04
		float		U;					// 0x08
		float		V;					// 0x0c
		float		OneOverZ;			// 0x10
		float		Z;					// 0x14: the depth * 65535
		long		Light;				// 0x18: the light level (0 .. 31)
	};


	// 28.4 fixed point helpers (Hecker).
	#define Fixed28_4Mul(a, b)		(((a) * (b)) / 16)
	#define Fixed28_4ToFloat(a)		((a) / 16.0f)


	// The smallest integer that is not less than a 28.4 value.
	inline long Ceil28_4(long value)
	{
		long ret;
		long numerator = value - 1 + 16;

		if(numerator >= 0)
		{
			ret = numerator / 16;
		}
		else
		{
			// Negative numerators.
			ret = -((-numerator) / 16);
			ret -= ((-numerator) % 16) ? 1 : 0;
		}

		return ret;
	}


	// The floor and the modulus of a division (the denominator must be
	// positive). The negative case changes the argument numerator: with
	// "-numerator" in each expression, icl gave other registers and a
	// smaller frame in CAffineEdge::Setup (0x10009960).
	inline void FloorDivMod(long numerator, long denominator, long &floor, long &mod)
	{
		if(numerator >= 0)
		{
			floor = numerator / denominator;
			mod = numerator % denominator;
		}
		else
		{
			numerator = -numerator;
			floor = -(numerator / denominator);
			mod = numerator % denominator;
			if(mod)
			{
				floor--;
				mod = denominator - mod;
			}
		}
	}


	// The base of the gradient classes (vtable .data 0x10037900).
	class CGradients
	{
	public:
						CGradients();						// 0x10007760
		virtual			~CGradients();					// 0x10007770
	};


	// The affine gradients: u, v and the light in 16.16 fixed point
	// (vtable .data 0x10037910; 0x40 bytes).
	class CAffineGradients : public CGradients
	{
	public:
						CAffineGradients();				// 0x100077b0 (EH)
		virtual			~CAffineGradients();				// 0x10007830 (EH)

		void			Setup(SpanVert *pVerts);			// 0x100078c0

		long			aU[3];				// 0x04
		long			aV[3];				// 0x10
		long			aZ[3];			// 0x1c
		long			dUdX;				// 0x28
		long			dUdY;				// 0x2c
		long			dVdX;				// 0x30
		long			dVdY;				// 0x34
		long			dZdX;			// 0x38
		long			dZdY;			// 0x3c
	};


	// The perspective gradients: 1/z, u/z and v/z as floats, the light in
	// 16.16 fixed point (vtable .data 0x10037920; 0x5c bytes).
	class CPerspGradients : public CGradients
	{
	public:
						CPerspGradients();				// 0x10007ba0 (EH)
		virtual			~CPerspGradients();				// 0x10007c20 (EH)

		// Gives the rounding direction of an edge (0x8000 or 0x7fff).
		void			GetEdgeRound(long *pRound, float dUdX, float dUdY,
							float uOverZ, float oneOverZ);	// 0x10007cb0
		void			Setup(SpanVert *pVerts);			// 0x10007d30

		float			aOneOverZ[3];		// 0x04
		float			aUOverZ[3];			// 0x10
		float			aVOverZ[3];			// 0x1c
		long			aZ[3];			// 0x28
		float			dOneOverZdX;		// 0x34
		float			dOneOverZdY;		// 0x38
		float			dUOverZdX;			// 0x3c
		float			dUOverZdY;			// 0x40
		float			dVOverZdX;			// 0x44
		float			dVOverZdY;			// 0x48
		long			dZdX;			// 0x4c
		long			dZdY;			// 0x50
		long			URound;				// 0x54
		long			VRound;				// 0x58
	};


	// The base of the perspective edge (vtable .data 0x10037940).
	class CEdge
	{
	public:
						CEdge();							// 0x100096d0
		virtual			~CEdge();							// 0x100096e0
	};


	// An edge for the affine gradients (vtable .data 0x10037950; 0x44
	// bytes).
	class CAffineEdge
	{
	public:
						CAffineEdge();					// 0x10009720
		virtual			~CAffineEdge();					// 0x10009730

		// Sets up X and Y only (the gradients are not used).
		void			SetupXY(CAffineGradients &gradients, SpanVert *pVerts,
							int top, int bottom);			// 0x10009740
		void			Setup(CAffineGradients &gradients, SpanVert *pVerts,
							int top, int bottom);			// 0x10009960

		// Steps to the next line (rast_draw.cpp has the one copy that
		// is not inline: 0x1000e050).
		void			Step()
		{
			X += XStep; Y++; Height--;
			U += UStep; V += VStep; Z += ZStep;

			ErrorTerm += Numerator;
			if(ErrorTerm >= Denominator)
			{
				X++;
				ErrorTerm -= Denominator;
				U += UStepExtra; V += VStepExtra; Z += ZStepExtra;
			}
		}

		// Steps x only (an edge on the right side).
		void			StepXY()
		{
			X += XStep; Y++; Height--;

			ErrorTerm += Numerator;
			if(ErrorTerm >= Denominator)
			{
				X++;
				ErrorTerm -= Denominator;
			}
		}

		long			X;					// 0x04
		long			XStep;				// 0x08
		long			Numerator;			// 0x0c
		long			Denominator;		// 0x10
		long			ErrorTerm;			// 0x14
		long			Y;					// 0x18
		long			Height;				// 0x1c
		long			U;					// 0x20
		long			UStep;				// 0x24
		long			UStepExtra;			// 0x28
		long			V;					// 0x2c
		long			VStep;				// 0x30
		long			VStepExtra;			// 0x34
		long			Z;				// 0x38
		long			ZStep;			// 0x3c
		long			ZStepExtra;		// 0x40
	};


	// An edge for the perspective gradients (vtable .data 0x10037960; 0x4c
	// bytes).
	class CPerspEdge : public CEdge
	{
	public:
						CPerspEdge();						// 0x10009c90 (EH)
		virtual			~CPerspEdge();					// 0x10009d10 (EH)

		void			Setup(CPerspGradients &gradients, SpanVert *pVerts,
							int top, int bottom);			// 0x10009da0

		// Steps to the next line.
		void			Step()
		{
			X += XStep; Y++; Height--;
			UOverZ += UOverZStep; VOverZ += VOverZStep; OneOverZ += OneOverZStep;
			Z += ZStep;

			ErrorTerm += Numerator;
			if(ErrorTerm >= Denominator)
			{
				X++;
				ErrorTerm -= Denominator;
				OneOverZ += OneOverZStepExtra; UOverZ += UOverZStepExtra; VOverZ += VOverZStepExtra;
			}
		}

		long			X;					// 0x04
		long			XStep;				// 0x08
		long			Numerator;			// 0x0c
		long			Denominator;		// 0x10
		long			ErrorTerm;			// 0x14
		long			Y;					// 0x18
		long			Height;				// 0x1c
		float			OneOverZ;			// 0x20
		float			OneOverZStep;		// 0x24
		float			OneOverZStepExtra;	// 0x28
		float			UOverZ;				// 0x2c
		float			UOverZStep;			// 0x30
		float			UOverZStepExtra;	// 0x34
		float			VOverZ;				// 0x38
		float			VOverZStep;			// 0x3c
		float			VOverZStepExtra;	// 0x40
		long			Z;				// 0x44
		long			ZStep;			// 0x48
	};

#endif  // __RAST_SPANS_H__
