// Extra Class for SMK numerator scorer base

#include "TsScoreSMKBase.hh"

#include "TsParameterManager.hh"

#include "G4EventManager.hh"
#include "G4ParticleDefinition.hh"
#include "G4Step.hh"
#include "G4SteppingManager.hh"
#include "G4SystemOfUnits.hh"
#include "G4Track.hh"
#include "G4TrackingManager.hh"
#include "G4UIcommand.hh"
#include "G4UserSteppingAction.hh"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <fstream>
#include <memory>
#include <sstream>
#include <string>
#include <unordered_map>

namespace {

struct IonQuality {
	G4int z;
	G4int a;
	G4double kineticEnergyMeV;
};

G4bool GetIonZA(const G4ParticleDefinition* particle, G4int& z, G4int& a)
{
	if (!particle)
		return false;

	const G4String& name = particle->GetParticleName();
	if (name == "proton") {
		z = 1;
		a = 1;
		return true;
	}
	if (name == "deuteron") {
		z = 1;
		a = 2;
		return true;
	}
	if (name == "triton") {
		z = 1;
		a = 3;
		return true;
	}
	if (name == "He3" || name == "helion") {
		z = 2;
		a = 3;
		return true;
	}
	if (name == "alpha") {
		z = 2;
		a = 4;
		return true;
	}

	G4int pdg = particle->GetPDGEncoding();
	if (pdg > 1000000000) {
		z = (pdg / 10000) % 1000;
		a = (pdg / 10) % 1000;
		return z > 0 && a > 0;
	}

	return false;
}

G4bool GetIonQuality(const G4Step& step, IonQuality& ion)
{
	if (!GetIonZA(step.GetTrack()->GetParticleDefinition(), ion.z, ion.a))
		return false;

	ion.kineticEnergyMeV = step.GetPreStepPoint()->GetKineticEnergy() / MeV;
	return true;
}

G4bool IsElectron(const G4Track& track)
{
	return track.GetParticleDefinition()->GetPDGEncoding() == 11;
}

} // namespace


class TsSMKSteppingAction final : public G4UserSteppingAction
{
public:
	explicit TsSMKSteppingAction(G4UserSteppingAction* previousAction)
	: fPreviousAction(previousAction)
	{
	}

	static TsSMKSteppingAction* Install()
	{
		auto* trackingManager = G4EventManager::GetEventManager()->GetTrackingManager();
		auto* previousAction = trackingManager->GetSteppingManager()->GetUserAction();
		auto* action = dynamic_cast<TsSMKSteppingAction*>(previousAction);
		if (!action) {
			action = new TsSMKSteppingAction(previousAction);
			// Keep the original action visible to TOPAS while Geant4 calls this wrapper.
			trackingManager->SetUserAction(action);
		}
		return action;
	}

	void UserSteppingAction(const G4Step* step) override
	{
		if (fPreviousAction)
			fPreviousAction->UserSteppingAction(step);

		if (step->GetNumberOfSecondariesInCurrentStep() == 0)
			return;

		const auto& track = *step->GetTrack();
		IonQuality ion{};
		if (!GetIonQuality(*step, ion) && !(IsElectron(track) && GetElectronOrigin(track, ion)))
			return;

		for (const auto* secondary : *step->GetSecondaryInCurrentStep()) {
			if (IsElectron(*secondary))
				fElectronOrigins[secondary] = {track.GetTrackID(), ion};
		}
	}

	G4bool GetElectronOrigin(const G4Track& electron, IonQuality& ion) const
	{
		const auto origin = fElectronOrigins.find(&electron);
		// Tracks discarded before transport can leave an address that Geant4 reuses.
		if (origin == fElectronOrigins.end() || origin->second.parentId != electron.GetParentID())
			return false;

		ion = origin->second.ion;
		return true;
	}

	void ForgetTrack(const G4Track& track)
	{
		const auto status = track.GetTrackStatus();
		if (status == fStopAndKill || status == fKillTrackAndSecondaries)
			fElectronOrigins.erase(&track);
	}

	void EndEvent()
	{
		fElectronOrigins.clear();
	}

private:
	struct ElectronOrigin {
		G4int parentId;
		IonQuality ion;
	};

	// The stepping manager owns this wrapper. The wrapper owns the action it delegates to.
	std::unique_ptr<G4UserSteppingAction> fPreviousAction;
	std::unordered_map<const G4Track*, ElectronOrigin> fElectronOrigins;
};


TsScoreSMKBase::TsScoreSMKBase(TsParameterManager* pM, TsMaterialManager* mM, TsGeometryManager* gM, TsScoringManager* scM, TsExtensionManager* eM,
							   G4String scorerName, G4String quantity, G4String outFileName, G4bool isSubScorer, SMKQuantity quantityToScore)
: TsVBinnedScorer(pM, mM, gM, scM, eM, scorerName, quantity, outFileName, isSubScorer),
  fQuantityToScore(quantityToScore),
  fEnergyIsPerNucleon(true),
  fClampEnergyToTableRange(true),
  fAbortIfIonMissingFromTable(false),
  fOutputWeightingFactor(1.0),
  fUsePerZTable(false)
{
	SetUnit("");

	if (!fPm->ParameterExists(GetFullParmName("SMKTableFile"))) {
		G4cerr << "Topas is exiting due to an error in SMK scorer setup." << G4endl;
		G4cerr << "Missing required parameter: " << GetFullParmName("SMKTableFile") << G4endl;
		fPm->AbortSession(1);
	}

	fTableFile = fPm->GetStringParameter(GetFullParmName("SMKTableFile"));

	if (fPm->ParameterExists(GetFullParmName("EnergyIsPerNucleon")))
		fEnergyIsPerNucleon = fPm->GetBooleanParameter(GetFullParmName("EnergyIsPerNucleon"));

	if (fPm->ParameterExists(GetFullParmName("ClampEnergyToTableRange")))
		fClampEnergyToTableRange = fPm->GetBooleanParameter(GetFullParmName("ClampEnergyToTableRange"));

	if (fPm->ParameterExists(GetFullParmName("AbortIfIonMissingFromTable")))
		fAbortIfIonMissingFromTable = fPm->GetBooleanParameter(GetFullParmName("AbortIfIonMissingFromTable"));

	if (fPm->ParameterExists(GetFullParmName("OutputWeightingFactor")))
		fOutputWeightingFactor = fPm->GetUnitlessParameter(GetFullParmName("OutputWeightingFactor"));

	LoadTable();
}


TsScoreSMKBase::~TsScoreSMKBase() {;}


void TsScoreSMKBase::UserHookForBeginOfTrack(const G4Track*)
{
	if (!fSteppingAction)
		fSteppingAction = TsSMKSteppingAction::Install();
}


void TsScoreSMKBase::UserHookForEndOfTrack(const G4Track* track)
{
	if (fSteppingAction && IsElectron(*track))
		fSteppingAction->ForgetTrack(*track);
}


void TsScoreSMKBase::UserHookForEndOfEvent()
{
	if (fSteppingAction)
		fSteppingAction->EndEvent();
}


void TsScoreSMKBase::UpdateForSpecificParameterChange(G4String parameter)
{
	G4String parameterLower = parameter;
	G4StrUtil::to_lower(parameterLower);

	if (parameterLower == GetFullParmNameLower("SMKTableFile")) {
		fTableFile = fPm->GetStringParameter(GetFullParmName("SMKTableFile"));
		LoadTable();
		fHadParameterChangeSinceLastRun = true;
	} else if (parameterLower == GetFullParmNameLower("EnergyIsPerNucleon")) {
		fEnergyIsPerNucleon = fPm->GetBooleanParameter(GetFullParmName("EnergyIsPerNucleon"));
		fHadParameterChangeSinceLastRun = true;
	} else if (parameterLower == GetFullParmNameLower("ClampEnergyToTableRange")) {
		fClampEnergyToTableRange = fPm->GetBooleanParameter(GetFullParmName("ClampEnergyToTableRange"));
		fHadParameterChangeSinceLastRun = true;
	} else if (parameterLower == GetFullParmNameLower("AbortIfIonMissingFromTable")) {
		fAbortIfIonMissingFromTable = fPm->GetBooleanParameter(GetFullParmName("AbortIfIonMissingFromTable"));
		fHadParameterChangeSinceLastRun = true;
	} else if (parameterLower == GetFullParmNameLower("OutputWeightingFactor")) {
		fOutputWeightingFactor = fPm->GetUnitlessParameter(GetFullParmName("OutputWeightingFactor"));
		fHadParameterChangeSinceLastRun = true;
	} else {
		TsVScorer::UpdateForSpecificParameterChange(parameter);
	}
}


void TsScoreSMKBase::LoadTable()
{
	fGenericTable.clear();
	fTablesByZ.clear();
	fUsePerZTable = false;

	std::ifstream input(fTableFile.c_str());
	if (!input) {
		G4cerr << "Topas is exiting due to an error in SMK scorer setup." << G4endl;
		G4cerr << "Could not open SMK table file: " << fTableFile << G4endl;
		fPm->AbortSession(1);
	}

	G4bool sawGenericTable = false;
	G4bool sawPerZTable = false;
	G4int currentFragmentZ = 0;
	std::string line;
	G4int lineNumber = 0;

	while (std::getline(input, line)) {
		lineNumber++;

		std::string::size_type hashPos = line.find('#');
		if (hashPos != std::string::npos)
			line = line.substr(0, hashPos);

		std::string::size_type slashPos = line.find("//");
		if (slashPos != std::string::npos)
			line = line.substr(0, slashPos);

		std::replace(line.begin(), line.end(), ',', ' ');
		std::replace(line.begin(), line.end(), '\t', ' ');

		std::istringstream tokenStream(line);
		std::string firstToken;
		tokenStream >> firstToken;
		if (firstToken == "Fragment") {
			std::string fragmentSymbol;
			tokenStream >> fragmentSymbol;
			currentFragmentZ = FragmentSymbolToZ(fragmentSymbol);
			if (currentFragmentZ <= 0) {
				G4cerr << "Topas is exiting due to an error in SMK scorer setup." << G4endl;
				G4cerr << "Unknown fragment symbol in SMK table line " << lineNumber << ": " << fragmentSymbol << G4endl;
				fPm->AbortSession(1);
			}
			continue;
		}

		std::istringstream lineStream(line);
		std::vector<G4double> values;
		G4double value;
		while (lineStream >> value)
			values.push_back(value);

		if (values.empty())
			continue;

		if (values.size() == 4) {
			if (currentFragmentZ > 0) {
				if (sawGenericTable) {
					G4cerr << "Topas is exiting due to an error in SMK scorer setup." << G4endl;
					G4cerr << "SMK table mixes generic rows and Fragment sections at line " << lineNumber << "." << G4endl;
					fPm->AbortSession(1);
				}

				sawPerZTable = true;
				TableEntry entry = { values[0], values[1], values[2], values[3] };
				fTablesByZ[currentFragmentZ].push_back(entry);
				continue;
			}

			if (sawPerZTable) {
				G4cerr << "Topas is exiting due to an error in SMK scorer setup." << G4endl;
				G4cerr << "SMK table mixes four-column and five-column rows at line " << lineNumber << "." << G4endl;
				fPm->AbortSession(1);
			}

			sawGenericTable = true;
			TableEntry entry = { values[0], values[1], values[2], values[3] };
			fGenericTable.push_back(entry);
		} else if (values.size() >= 5) {
			if (sawGenericTable) {
				G4cerr << "Topas is exiting due to an error in SMK scorer setup." << G4endl;
				G4cerr << "SMK table mixes four-column and five-column rows at line " << lineNumber << "." << G4endl;
				fPm->AbortSession(1);
			}

			sawPerZTable = true;
			G4int z = static_cast<G4int>(std::floor(values[0] + 0.5));
			if (z <= 0 || std::fabs(values[0] - z) > 1.e-6) {
				G4cerr << "Topas is exiting due to an error in SMK scorer setup." << G4endl;
				G4cerr << "Invalid Z value in SMK table line " << lineNumber << "." << G4endl;
				fPm->AbortSession(1);
			}

			TableEntry entry = { values[1], values[2], values[3], values[4] };
			fTablesByZ[z].push_back(entry);
		} else {
			G4cerr << "Topas is exiting due to an error in SMK scorer setup." << G4endl;
			G4cerr << "SMK table line " << lineNumber << " has fewer than four numeric columns." << G4endl;
			fPm->AbortSession(1);
		}
	}

	if (sawGenericTable) {
		std::sort(fGenericTable.begin(), fGenericTable.end(),
				  [](const TableEntry& a, const TableEntry& b) { return a.energyMeVPerU < b.energyMeVPerU; });
		ValidateTable(fGenericTable, "generic table");
	} else if (sawPerZTable) {
		fUsePerZTable = true;
		for (auto& kv : fTablesByZ) {
			std::sort(kv.second.begin(), kv.second.end(),
					  [](const TableEntry& a, const TableEntry& b) { return a.energyMeVPerU < b.energyMeVPerU; });
			G4String tableName = "Z=";
			tableName += G4UIcommand::ConvertToString(kv.first);
			ValidateTable(kv.second, tableName);
		}
	} else {
		G4cerr << "Topas is exiting due to an error in SMK scorer setup." << G4endl;
		G4cerr << "SMK table file contains no usable rows: " << fTableFile << G4endl;
		fPm->AbortSession(1);
	}
}


void TsScoreSMKBase::ValidateTable(const std::vector<TableEntry>& table, const G4String& tableName)
{
	if (table.size() < 2) {
		G4cerr << "Topas is exiting due to an error in SMK scorer setup." << G4endl;
		G4cerr << "SMK " << tableName << " must contain at least two energy rows." << G4endl;
		fPm->AbortSession(1);
	}

	for (size_t i = 1; i < table.size(); i++) {
		if (table[i].energyMeVPerU <= table[i - 1].energyMeVPerU) {
			G4cerr << "Topas is exiting due to an error in SMK scorer setup." << G4endl;
			G4cerr << "SMK " << tableName << " has duplicate or non-increasing energies near "
				   << table[i].energyMeVPerU << " MeV/u." << G4endl;
			fPm->AbortSession(1);
		}
	}
}


G4int TsScoreSMKBase::FragmentSymbolToZ(const std::string& symbol) const
{
	if (symbol.empty())
		return 0;

	std::string normalized = symbol;
	normalized[0] = static_cast<char>(std::toupper(static_cast<unsigned char>(normalized[0])));
	for (size_t i = 1; i < normalized.size(); i++)
		normalized[i] = static_cast<char>(std::tolower(static_cast<unsigned char>(normalized[i])));

	static const char* symbols[] = {
		"",
		"H", "He", "Li", "Be", "B", "C", "N", "O", "F", "Ne",
		"Na", "Mg", "Al", "Si", "P", "S", "Cl", "Ar", "K", "Ca",
		"Sc", "Ti", "V", "Cr", "Mn", "Fe", "Co", "Ni", "Cu", "Zn"
	};

	for (G4int z = 1; z < static_cast<G4int>(sizeof(symbols) / sizeof(symbols[0])); z++) {
		if (normalized == symbols[z])
			return z;
	}

	return 0;
}


G4bool TsScoreSMKBase::LookupTableValue(G4int z, G4double energyMeVPerU, G4double& value) const
{
	const std::vector<TableEntry>* table = nullptr;

	if (fUsePerZTable) {
		auto it = fTablesByZ.find(z);
		if (it == fTablesByZ.end()) {
			if (fAbortIfIonMissingFromTable) {
				G4cerr << "Topas is exiting due to an error in SMK scorer setup." << G4endl;
				G4cerr << "No SMK table data found for ion Z=" << z << "." << G4endl;
				fPm->AbortSession(1);
			}
			if (z > fTablesByZ.rbegin()->first) {
				table = &(fTablesByZ.rbegin()->second);
			} else {
				return false;
			}
		} else {
			table = &(it->second);
		}
	} else {
		table = &fGenericTable;
	}

	if (energyMeVPerU < table->front().energyMeVPerU) {
		if (!fClampEnergyToTableRange)
			return false;
		value = SelectValue(table->front());
		return true;
	}
	if (energyMeVPerU == table->front().energyMeVPerU) {
		value = SelectValue(table->front());
		return true;
	}

	if (energyMeVPerU > table->back().energyMeVPerU) {
		if (!fClampEnergyToTableRange)
			return false;
		value = SelectValue(table->back());
		return true;
	}
	if (energyMeVPerU == table->back().energyMeVPerU) {
		value = SelectValue(table->back());
		return true;
	}

	auto upperIt = std::lower_bound(
		table->begin(), table->end(), energyMeVPerU,
		[](const TableEntry& entry, G4double e) { return entry.energyMeVPerU < e; });

	const TableEntry& upper = *upperIt;
	const TableEntry& lower = *(upperIt - 1);
	G4double fraction = 0.;
	if (energyMeVPerU > 0. && lower.energyMeVPerU > 0. && upper.energyMeVPerU > 0.) {
		fraction = (std::log(energyMeVPerU) - std::log(lower.energyMeVPerU)) /
				   (std::log(upper.energyMeVPerU) - std::log(lower.energyMeVPerU));
	} else {
		fraction = (energyMeVPerU - lower.energyMeVPerU) / (upper.energyMeVPerU - lower.energyMeVPerU);
	}
	value = SelectValue(lower) + fraction * (SelectValue(upper) - SelectValue(lower));
	return true;
}


G4double TsScoreSMKBase::SelectValue(const TableEntry& entry) const
{
	if (fQuantityToScore == ScoreAd)
		return entry.zd;
	if (fQuantityToScore == ScoreAdStar)
		return entry.zdStar;
	return entry.zn;
}


G4bool TsScoreSMKBase::ProcessHits(G4Step* aStep, G4TouchableHistory*)
{
	if (!fIsActive) {
		fSkippedWhileInactive++;
		return false;
	}

	G4double edep = aStep->GetTotalEnergyDeposit();
	if (edep <= 0.)
		return false;

	const auto& track = *aStep->GetTrack();
	IonQuality ion{};
	if (IsElectron(track)) {
		if (!fSteppingAction || !fSteppingAction->GetElectronOrigin(track, ion))
			return false;
	} else if (!GetIonQuality(*aStep, ion)) {
		return false;
	}

	const G4double lookupEnergy = fEnergyIsPerNucleon
		? ion.kineticEnergyMeV / ion.a : ion.kineticEnergyMeV;

	G4double tableValue = 0.;
	if (!LookupTableValue(ion.z, lookupEnergy, tableValue))
		return false;

	ResolveSolid(aStep);

	G4double density = aStep->GetPreStepPoint()->GetMaterial()->GetDensity();
	G4double doseGy = edep / (density * GetCubicVolume(aStep)) / gray;
	doseGy *= aStep->GetPreStepPoint()->GetWeight() * fOutputWeightingFactor;

	AccumulateHit(aStep, doseGy * tableValue);
	return true;
}
