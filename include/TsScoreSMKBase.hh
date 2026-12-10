#ifndef TsScoreSMKBase_hh
#define TsScoreSMKBase_hh

#include "TsVBinnedScorer.hh"

#include <map>
#include <string>
#include <vector>

class G4Track;
class TsSMKSteppingAction;

class TsScoreSMKBase : public TsVBinnedScorer
{
public:
	enum SMKQuantity {
		ScoreAd,
		ScoreAdStar,
		ScoreAn
	};

	TsScoreSMKBase(TsParameterManager* pM, TsMaterialManager* mM, TsGeometryManager* gM, TsScoringManager* scM, TsExtensionManager* eM,
				   G4String scorerName, G4String quantity, G4String outFileName, G4bool isSubScorer, SMKQuantity quantityToScore);

	virtual ~TsScoreSMKBase();

	G4bool ProcessHits(G4Step*, G4TouchableHistory*) override;
	void UserHookForBeginOfTrack(const G4Track*) override;
	void UserHookForEndOfTrack(const G4Track*) override;
	void UserHookForEndOfEvent() override;

	void UpdateForSpecificParameterChange(G4String) override;

private:
	struct TableEntry {
		G4double energyMeVPerU;
		G4double zd;
		G4double zdStar;
		G4double zn;
	};

	void LoadTable();
	void ValidateTable(const std::vector<TableEntry>& table, const G4String& tableName);
	G4int FragmentSymbolToZ(const std::string& symbol) const;
	G4bool LookupTableValue(G4int z, G4double energyMeVPerU, G4double& value) const;
	G4double SelectValue(const TableEntry& entry) const;

	TsSMKSteppingAction* fSteppingAction = nullptr;
	SMKQuantity fQuantityToScore;
	G4String fTableFile;
	G4bool fEnergyIsPerNucleon;
	G4bool fClampEnergyToTableRange;
	G4bool fAbortIfIonMissingFromTable;
	G4double fOutputWeightingFactor;
	G4bool fUsePerZTable;
	std::vector<TableEntry> fGenericTable;
	std::map<G4int, std::vector<TableEntry> > fTablesByZ;
};

#endif
