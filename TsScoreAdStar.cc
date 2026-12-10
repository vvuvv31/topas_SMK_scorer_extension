// Scorer for AdStar

#include "TsScoreAdStar.hh"

TsScoreAdStar::TsScoreAdStar(TsParameterManager* pM, TsMaterialManager* mM, TsGeometryManager* gM, TsScoringManager* scM, TsExtensionManager* eM,
							 G4String scorerName, G4String quantity, G4String outFileName, G4bool isSubScorer)
: TsScoreOSMKBase(pM, mM, gM, scM, eM, scorerName, quantity, outFileName, isSubScorer, TsScoreOSMKBase::ScoreAdStar)
{
}


TsScoreAdStar::~TsScoreAdStar() {;}
