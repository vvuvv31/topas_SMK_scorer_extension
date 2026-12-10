// Scorer for SMK

#include "TsScoreSMK.hh"

#include "TsParameterManager.hh"

#include "G4SystemOfUnits.hh"

#include <cmath>
#include <limits>
#include <memory>

TsScoreSMK::TsScoreSMK(TsParameterManager* pM, TsMaterialManager* mM, TsGeometryManager* gM,
                       TsScoringManager* scM, TsExtensionManager* eM, G4String scorerName,
                       G4String quantity, G4String outFileName, G4bool isSubScorer)
: TsVBinnedScorer(pM, mM, gM, scM, eM, scorerName, quantity, outFileName, isSubScorer),
  fAlpha0(ReadCoefficient("Alpha0PerGy")),
  fBeta0(ReadCoefficient("Beta0PerGy2"))
{
    const auto reportName = GetFullParmName("Report");
    if (fPm->ParameterExists(reportName)) {
        std::unique_ptr<G4String[]> report(fPm->GetStringVector(reportName));
        if (fPm->GetVectorLength(reportName) != 1 || G4StrUtil::to_lower_copy(report[0]) != "sum") {
            G4cerr << reportName << " must contain only Sum. SMK combines accumulated dose and moments." << G4endl;
            fPm->AbortSession(1);
        }
    }

    const auto resultName = GetFullParmName("Result");
    G4String result = "survival";
    if (fPm->ParameterExists(resultName))
        result = G4StrUtil::to_lower_copy(fPm->GetStringParameter(resultName));

    if (result == "biologicaldose") {
        fResult = BiologicalDose;
    } else if (result == "rbe") {
        fResult = RBE;
    } else if (result != "survival") {
        G4cerr << resultName << " must be Survival, BiologicalDose, or RBE." << G4endl;
        fPm->AbortSession(1);
    }

    if (fResult != Survival) {
        fAlphaRef = ReadCoefficient("AlphaRefPerGy");
        fBetaRef = ReadCoefficient("BetaRefPerGy2");
        if (fAlphaRef == 0. && fBetaRef == 0.) {
            G4cerr << resultName << " requires a positive alpha or beta for the reference radiation." << G4endl;
            fPm->AbortSession(1);
        }
    }

    SetUnit(fResult == BiologicalDose ? "Gy" : "");
    InstantiateSubScorer("DoseToMedium", outFileName);
    InstantiateSubScorer("Ad", outFileName);
    InstantiateSubScorer("AdStar", outFileName);
    InstantiateSubScorer("AnStar", outFileName);
}

G4double TsScoreSMK::ReadCoefficient(const G4String& name)
{
    const auto parameter = GetFullParmName(name);
    const auto value = fPm->GetUnitlessParameter(parameter);
    if (!std::isfinite(value) || value < 0.) {
        G4cerr << parameter << " must be finite and nonnegative." << G4endl;
        fPm->AbortSession(1);
    }
    return value;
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
    const auto& dose = GetMomentMap("DoseToMedium");
    const auto& ad = GetMomentMap("Ad");
    const auto& adStar = GetMomentMap("AdStar");
    const auto& an = GetMomentMap("AnStar");

    for (std::size_t i = 0; i < dose.size(); ++i) {
        const G4double doseGy = dose[i] / gray;
        if (doseGy == 0.) {
            fFirstMomentMap[i] = fResult == Survival ? 1. : 0.;
        } else {
            fFirstMomentMap[i] = Evaluate(doseGy, ad[i] / doseGy, adStar[i] / doseGy, an[i] / doseGy);
        }
    }
    return 0;
}

G4double TsScoreSMK::Evaluate(G4double dose, G4double zd, G4double zdStar, G4double zn) const
{
    const auto undefined = std::numeric_limits<G4double>::quiet_NaN();
    if (!(dose > 0. && zd > 0. && zdStar >= 0. && zn >= 0.))
        return undefined;

    const G4double alpha = fAlpha0 + fBeta0 * zdStar;
    const G4double beta = fBeta0 * zdStar / zd;
    const G4double slope = alpha + 2. * beta * dose;
    const G4double gammaDose = zn * (0.5 * slope * slope - beta) * dose;
    if (!(gammaDose > -1.))
        return undefined;

    const G4double effect = (alpha + beta * dose) * dose - std::log1p(gammaDose);
    if (!std::isfinite(effect) || effect < 0.)
        return undefined;
    if (fResult == Survival)
        return std::exp(-effect);

    const G4double referenceDose = effect == 0. ? 0.
        : 2. * effect / (fAlphaRef + std::sqrt(fAlphaRef * fAlphaRef + 4. * fBetaRef * effect));
    return fResult == BiologicalDose ? referenceDose * gray : referenceDose / dose;
}
