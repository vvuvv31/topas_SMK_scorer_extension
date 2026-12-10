#ifndef TsScoreOSMKBase_hh
#define TsScoreOSMKBase_hh

#include "TsVBinnedScorer.hh"

#include <map>
#include <string>
#include <vector>

class G4ParticleDefinition;

class TsScoreOSMKBase : public TsVBinnedScorer
{
public:
	enum OSMKQuantity {
		ScoreAd,
		ScoreAdStar,
		ScoreAnStar
	};

	TsScoreOSMKBase(TsParameterManager* pM, TsMaterialManager* mM, TsGeometryManager* gM, TsScoringManager* scM, TsExtensionManager* eM,
					G4String scorerName, G4String quantity, G4String outFileName, G4bool isSubScorer, OSMKQuantity quantityToScore);

	virtual ~TsScoreOSMKBase();

	G4bool ProcessHits(G4Step*, G4TouchableHistory*);

	void UpdateForSpecificParameterChange(G4String);

private:
	struct TableEntry {
		G4double energyMeVPerU;
		G4double zd;
		G4double zdStar;
		G4double znStar;
	};

	void LoadTable();
	void ValidateTable(const std::vector<TableEntry>& table, const G4String& tableName);
	G4int FragmentSymbolToZ(const std::string& symbol) const;
	G4bool GetIonZA(const G4ParticleDefinition* particle, G4int& z, G4int& a) const;
	G4bool LookupTableValue(G4int z, G4double energyMeVPerU, G4double& value) const;
	G4double SelectValue(const TableEntry& entry) const;

	OSMKQuantity fQuantityToScore;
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
