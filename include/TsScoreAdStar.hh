#ifndef TsScoreAdStar_hh
#define TsScoreAdStar_hh

#include "TsScoreSMKBase.hh"

class TsScoreAdStar : public TsScoreSMKBase
{
public:
	TsScoreAdStar(TsParameterManager* pM, TsMaterialManager* mM, TsGeometryManager* gM, TsScoringManager* scM, TsExtensionManager* eM,
				  G4String scorerName, G4String quantity, G4String outFileName, G4bool isSubScorer);

	virtual ~TsScoreAdStar();
};

#endif
