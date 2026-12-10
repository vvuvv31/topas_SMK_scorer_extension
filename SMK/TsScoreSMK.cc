// Scorer for SMK

#include "TsScoreSMK.hh"

#include "TsParameterManager.hh"

#include <memory>

TsScoreSMK::TsScoreSMK(TsParameterManager* pM, TsMaterialManager* mM, TsGeometryManager* gM,
                       TsScoringManager* scM, TsExtensionManager* eM, G4String scorerName,
                       G4String quantity, G4String outFileName, G4bool isSubScorer)
: TsVBinnedScorer(pM, mM, gM, scM, eM, scorerName, quantity, outFileName, isSubScorer)
{
    const auto reportName = GetFullParmName("Report");
    if (fPm->ParameterExists(reportName)) {
        std::unique_ptr<G4String[]> report(fPm->GetStringVector(reportName));
        if (fPm->GetVectorLength(reportName) != 1 || G4StrUtil::to_lower_copy(report[0]) != "sum") {
            G4cerr << reportName << " must contain only Sum. SMK reports a per-voxel sum." << G4endl;
            fPm->AbortSession(1);
        }
    }

    const auto resultName = GetFullParmName("Result");
    const auto result = G4StrUtil::to_lower_copy(fPm->GetStringParameter(resultName));
    if (result == "dtotal") {
        fSubScorerQuantity = "DoseToMedium";
    } else if (result == "ad") {
        fSubScorerQuantity = "Ad";
    } else if (result == "adstar") {
        fSubScorerQuantity = "AdStar";
    } else if (result == "anstar") {
        fSubScorerQuantity = "AnStar";
    } else {
        G4cerr << resultName << " must be Dtotal, Ad, AdStar, or AnStar." << G4endl;
        fPm->AbortSession(1);
    }

    SetUnit(result == "dtotal" ? "Gy" : "");
    InstantiateSubScorer(fSubScorerQuantity, outFileName);
}

const std::vector<G4double>& TsScoreSMK::GetMomentMap(const G4String& name)
{
    const auto* scorer = dynamic_cast<TsVBinnedScorer*>(GetSubScorer(name));
    if (!scorer || scorer->fFirstMomentMap.size() != fFirstMomentMap.size()) {
        G4cerr << GetName() << " requires matching summed bins for subscorer " << name << "." << G4endl;
        fPm->AbortSession(1);
    }
    return scorer->fFirstMomentMap;
}

G4int TsScoreSMK::CombineSubScorers()
{
    fFirstMomentMap = GetMomentMap(fSubScorerQuantity);
    return 0;
}
