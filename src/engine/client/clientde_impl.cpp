// clientde_impl.cpp -- STAND-IN: partly written (src/engine/SPLIT.md, package P2).
// Client.exe 0x404a70..0x40d97b (288 functions).
//------------------------------------------------------------------
//
//	FILE	  : clientde_impl.cpp
//
//	PURPOSE	  : The engine's implementation of ClientDE (the client
//              interface that cshell.dll sees: AppHeaders/client_de.h)
//              and of its CPhysicsLT.
//
//------------------------------------------------------------------

// Includes....
#include "bdefs.h"
#include "client_de.h"


// The class that implements the virtual functions of ClientDE. The name
// is from the LithTech 3.x engine (client/src/clientde_impl.cpp); the
// RETURN_ERROR strings say "ClientDE::...". Only the functions written so
// far are declared here: add the others in vtable order.
class CLTClient : public ClientDE
{
public:

	DRESULT	SetupEuler(DRotation *pRotation, float pitch, float yaw, float roll);
	DRESULT	GetRotationVectors(DRotation *pRotation, DVector *pUp, DVector *pRight, DVector *pForward);
};


// Client 0x406220.
DRESULT CLTClient::GetRotationVectors(DRotation *pRotation, DVector *pUp, DVector *pRight, DVector *pForward)
{
	if (!pRotation || !pUp || !pRight || !pForward)
		RETURN_ERROR(2, ClientDE::GetRotationVectors, DE_INVALIDPARAMS);

	return m_pCommonLT->GetRotationVectors(*pRotation, *pUp, *pRight, *pForward);
}


// Client 0x4062a0.
DRESULT CLTClient::SetupEuler(DRotation *pRotation, float pitch, float yaw, float roll)
{
	if (!pRotation)
		RETURN_ERROR(2, ClientDE::SetupEuler, DE_INVALIDPARAMS);

	return m_pCommonLT->SetupEuler(*pRotation, pitch, yaw, roll);
}
