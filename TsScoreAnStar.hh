#ifndef TsScoreAnStar_hh
#define TsScoreAnStar_hh

#include "TsScoreOSMKBase.hh"

class TsScoreAnStar : public TsScoreOSMKBase
{
public:
	TsScoreAnStar(TsParameterManager* pM, TsMaterialManager* mM, TsGeometryManager* gM, TsScoringManager* scM, TsExtensionManager* eM,
				  G4String scorerName, G4String quantity, G4String outFileName, G4bool isSubScorer);

	virtual ~TsScoreAnStar();
};

#endif
