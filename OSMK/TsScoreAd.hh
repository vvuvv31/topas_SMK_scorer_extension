#ifndef TsScoreAd_hh
#define TsScoreAd_hh

#include "TsScoreOSMKBase.hh"

class TsScoreAd : public TsScoreOSMKBase
{
public:
	TsScoreAd(TsParameterManager* pM, TsMaterialManager* mM, TsGeometryManager* gM, TsScoringManager* scM, TsExtensionManager* eM,
			  G4String scorerName, G4String quantity, G4String outFileName, G4bool isSubScorer);

	virtual ~TsScoreAd();
};

#endif
