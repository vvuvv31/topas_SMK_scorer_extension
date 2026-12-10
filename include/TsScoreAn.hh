#ifndef TsScoreAn_hh
#define TsScoreAn_hh

#include "TsScoreSMKBase.hh"

class TsScoreAn : public TsScoreSMKBase
{
public:
	TsScoreAn(TsParameterManager* pM, TsMaterialManager* mM, TsGeometryManager* gM, TsScoringManager* scM, TsExtensionManager* eM,
			  G4String scorerName, G4String quantity, G4String outFileName, G4bool isSubScorer);

	virtual ~TsScoreAn();
};

#endif
