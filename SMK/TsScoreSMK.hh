#ifndef TsScoreSMK_hh
#define TsScoreSMK_hh

#include "TsVBinnedScorer.hh"

class TsScoreSMK : public TsVBinnedScorer
{
public:
    TsScoreSMK(TsParameterManager*, TsMaterialManager*, TsGeometryManager*, TsScoringManager*,
               TsExtensionManager*, G4String scorerName, G4String quantity, G4String outFileName,
               G4bool isSubScorer);

    G4bool ProcessHits(G4Step*, G4TouchableHistory*) override { return false; }
    G4int CombineSubScorers() override;

private:
    const std::vector<G4double>& GetMomentMap(const G4String& name);

    G4String fSubScorerQuantity;
};

#endif
