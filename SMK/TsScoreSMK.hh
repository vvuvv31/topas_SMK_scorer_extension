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
    enum Result { Survival, BiologicalDose, RBE };

    G4double ReadCoefficient(const G4String& name);
    const std::vector<G4double>& GetMomentMap(const G4String& name);
    G4double Evaluate(G4double dose, G4double zd, G4double zdStar, G4double zn) const;

    G4double fAlpha0;
    G4double fBeta0;
    G4double fAlphaRef = 0.;
    G4double fBetaRef = 0.;
    Result fResult = Survival;
};

#endif
