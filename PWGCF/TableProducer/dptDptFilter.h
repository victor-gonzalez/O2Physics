// Copyright 2019-2020 CERN and copyright holders of ALICE O2.
// See https://alice-o2.web.cern.ch/copyright for details of the copyright holders.
// All rights not expressly granted are reserved.
//
// This software is distributed under the terms of the GNU General Public
// License v3 (GPL Version 3), copied verbatim in the file "COPYING".
//
// In applying this license CERN does not waive the privileges and immunities
// granted to it by virtue of its status as an Intergovernmental Organization
// or submit itself to any jurisdiction.

/// \file dptDptFilter.h
/// \brief Filters collisions and tracks according to selection criteria
/// \author victor.gonzalez.sebastian@gmail.com

#ifndef PWGCF_TABLEPRODUCER_DPTDPTFILTER_H_
#define PWGCF_TABLEPRODUCER_DPTDPTFILTER_H_

#include "PWGCF/Core/AnalysisConfigurableCuts.h"
#include "PWGCF/Core/cutVariants.h"

#include "Common/CCDB/EventSelectionParams.h"
#include "Common/CCDB/RCTSelectionFlags.h"
#include "Common/CCDB/TriggerAliases.h"
#include "Common/Core/MetadataHelper.h"
#include "Common/Core/RecoDecay.h"
#include "Common/Core/TableHelper.h"
#include "Common/Core/TrackSelection.h"
#include "Common/Core/TrackSelectionDefaults.h"
#include "Common/DataModel/Centrality.h"
#include "Common/DataModel/EventSelection.h"
#include "Common/DataModel/Multiplicity.h"
#include "Common/DataModel/TrackSelectionTables.h"

#include <CommonConstants/MathConstants.h>
#include <CommonConstants/PhysicsConstants.h>
#include <Framework/AnalysisDataModel.h>
#include <Framework/Array2D.h>
#include <Framework/Configurable.h>
#include <Framework/DataTypes.h>
#include <Framework/Logger.h>
#include <ReconstructionDataFormats/PID.h>

#include <TF1.h>
#include <TFormula.h>
#include <TH1.h>
#include <TList.h>
#include <TMCProcess.h>
#include <TObjArray.h>
#include <TPDGCode.h>
#include <TString.h>

#include <sys/types.h>

#include <Rtypes.h>

#include <algorithm>
#include <bitset>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <ctime>
#include <fstream>
#include <functional>
#include <iomanip>
#include <map>
#include <optional>
#include <sstream>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace o2
{
namespace aod
{
using CollisionsEvSelCent = soa::Join<aod::Collisions, aod::Mults, aod::EvSels, aod::CentFV0As, aod::CentFT0Ms, aod::CentFT0As, aod::CentFT0Cs, aod::CentNTPVs>;
using CollisionEvSelCent = soa::Join<aod::Collisions, aod::Mults, aod::EvSels, aod::CentFV0As, aod::CentFT0Ms, aod::CentFT0As, aod::CentFT0Cs, aod::CentNTPVs>::iterator;
using CollisionsEvSelRun2Cent = soa::Join<aod::Collisions, aod::Mults, aod::EvSels, aod::CentRun2V0Ms, aod::CentRun2CL0s, aod::CentRun2CL1s>;
using CollisionEvSelRun2Cent = soa::Join<aod::Collisions, aod::Mults, aod::EvSels, aod::CentRun2V0Ms, aod::CentRun2CL0s, aod::CentRun2CL1s>::iterator;
using CollisionsEvSel = soa::Join<aod::Collisions, aod::Mults, aod::EvSels>;
using CollisionEvSel = soa::Join<aod::Collisions, aod::Mults, aod::EvSels>::iterator;
using TrackData = soa::Join<aod::Tracks, aod::TracksCov, aod::TracksExtra, aod::TracksDCA, aod::TrackSelection>::iterator;
} // namespace aod
namespace analysis
{
namespace dptdptfilter
{
/// \enum SystemType
/// \brief The type of the system under analysis
enum SystemType {
  SystemNoSystem = 0, ///< no system defined
  SystemPp,           ///< **p-p** system
  SystemPPb,          ///< **p-Pb** system
  SystemPbp,          ///< **Pb-p** system
  SystemPbPb,         ///< **Pb-Pb** system
  SystemXeXe,         ///< **Xe-Xe** system
  SystemPpRun3,       ///< **p-p Run 3** system
  SystemPbPbRun3,     ///< **Pb-Pb Run 3** system
  SystemNeNeRun3,     ///< **Ne-Ne Run 3** system
  SystemOORun3,       ///< **O-O Run 3** system
  SystemPORun3,       ///< **p-O Run 3** system
  SystemNoOfSystems   ///< number of handled systems
};

/// @brief SystemType prefix increment operator
/// @param ipar value
/// @return the incremented value
inline SystemType& operator++(SystemType& ipar)
{
  return ipar = static_cast<SystemType>(static_cast<int>(ipar) + 1);
}

/// @brief SystemType postfix increment operator
/// @param ipar the value
/// @param empty
/// @return the same value
inline SystemType operator++(SystemType& ipar, int)
{
  SystemType iparTmp(ipar);
  ++ipar;
  return iparTmp;
}

/// \std::map systemInternalCodesMap
/// \brief maps system names to internal system codes
static const std::map<std::string_view, int> systemInternalCodesMap{
  {"", SystemNoSystem},
  {"pp", SystemPp},
  {"pPb", SystemPPb},
  {"Pbp", SystemPbp},
  {"PbPb", SystemPbPb},
  {"XeXe", SystemXeXe},
  {"ppRun3", SystemPpRun3},
  {"PbPbRun3", SystemPbPbRun3},
  {"NeNeRun3", SystemNeNeRun3},
  {"OORun3", SystemOORun3},
  {"pORun3", SystemPORun3}};

/// \std::map systemExternalNamesMap
/// \brief maps system internal codes to system external names
static const std::map<int, std::string_view> systemExternalNamesMap{
  {SystemNoSystem, ""},
  {SystemPp, "pp"},
  {SystemPPb, "pPb"},
  {SystemPbp, "Pbp"},
  {SystemPbPb, "PbPb"},
  {SystemXeXe, "XeXe"},
  {SystemPpRun3, "ppRun3"},
  {SystemPbPbRun3, "PbPbRun3"},
  {SystemNeNeRun3, "NeNeRun3"},
  {SystemOORun3, "OORun3"},
  {SystemPORun3, "pORun3"}};

/// \enum DataType
/// \brief Which kind of data is the task addressing
enum DataType {
  kData = 0,     ///< actual data, not generated
  kMC,           ///< Generator level and detector level
  kFastMC,       ///< Gererator level but stored dataset
  kOnTheFly,     ///< On the fly generator level data
  kDataNoEvtSel, ///< actual data but not event selection available yet
  knGenData      ///< number of different generator data types
};

/// \enum CentMultEstimatorType
/// \brief The detector used to estimate centrality/multiplicity
enum CentMultEstimatorType {
  CentMultNOCM = 0,      ///< do not use centrality/multiplicity estimator
  CentMultV0M,           ///< V0M centrality/multiplicity estimator Run 1/2
  CentMultCL0,           ///< CL0 centrality/multiplicity estimator Run 1/2
  CentMultCL1,           ///< CL1 centrality/multiplicity estimator Run 1/2
  CentMultFV0A,          ///< FV0A centrality/multiplicity estimator Run 3
  CentMultFT0M,          ///< FT0M centrality/multiplicity estimator Run 3
  CentMultFT0A,          ///< FT0A centrality/multiplicity estimator Run 3
  CentMultFT0C,          ///< FT0C centrality/multiplicity estimator Run 3
  CentMultNTPV,          ///< NTPV centrality/multiplicity estimator Run 3
  CentMultNOOFESTIMATORS ///< number of centrality/mutiplicity estimator
};

/// \std::map estimatorInternalCodesMap
/// \brief maps centrality/multiplicity estimator names to internal estimator codes
static const std::map<std::string_view, int> estimatorInternalCodesMap{
  {"NOCM", CentMultNOCM},
  {"V0M", CentMultV0M},
  {"CL0", CentMultCL0},
  {"CL1", CentMultCL1},
  {"FV0A", CentMultFV0A},
  {"FT0M", CentMultFT0M},
  {"FT0A", CentMultFT0A},
  {"FT0C", CentMultFT0C},
  {"NTPV", CentMultNTPV}};

/// \std::map estimatorExternalNamesMap
/// \brief maps internal estimator codes to centrality/multiplicity estimator external names
static const std::map<int, std::string_view> estimatorExternalNamesMap{
  {CentMultNOCM, "NOCM"},
  {CentMultV0M, "V0M"},
  {CentMultCL0, "CL0"},
  {CentMultCL1, "CL1"},
  {CentMultFV0A, "FV0A"},
  {CentMultFT0M, "FT0M"},
  {CentMultFT0A, "FT0A"},
  {CentMultFT0C, "FT0C"},
  {CentMultNTPV, "NTPV"}};

/// \enum MultSourceType
/// \brief The multiplicity source
enum MultSourceType {
  MultSourceT0A = 0,        ///< T0A multiplicity
  MultSourceT0C,            ///< T0C multiplicity
  MultSourceT0M,            ///< T0M multiplicity
  MultSourceV0A,            ///< V0A multiplicity
  MultSourceV0C,            ///< V0C multiplicity
  MultSourceV0M,            ///< V0M multiplicity
  MultSourceNtracks,        ///< number of tracks multiplicity
  MultSourcePvContributors, ///< number of primary vertex contributors
  MultSourceNOOFSOURCES     ///< number multiplicity sources
};

/// \enum MultRunType
/// \brief The multiplicity LHC run
enum MultRunType {
  MultRunRUN1RUN2 = 0, ///< LHC Run 1 or Run 2
  MultRunRUN3,         ///< LHC Run 3
  MultRunNOOFRUNS      ///< number of runs for multiplicity
};

/// \std::map multRunForSystemMap
/// \brief maps the system to the lhc Run for multiplicity
static const std::map<int, MultRunType> multRunForSystemMap{
  {SystemNoSystem, MultRunRUN1RUN2},
  {SystemPp, MultRunRUN1RUN2},
  {SystemPPb, MultRunRUN1RUN2},
  {SystemPbp, MultRunRUN1RUN2},
  {SystemPbPb, MultRunRUN1RUN2},
  {SystemXeXe, MultRunRUN1RUN2},
  {SystemPpRun3, MultRunRUN3},
  {SystemPbPbRun3, MultRunRUN3},
  {SystemNeNeRun3, MultRunRUN3},
  {SystemOORun3, MultRunRUN3},
  {SystemPORun3, MultRunRUN3}};

/// \std::map estimatorMultiplicitySourceMap
/// \brief maps internal estimator codes internal multiplicity sources
static const std::map<int, int> estimatorMultiplicitySourceMap{
  {CentMultNOCM, MultSourceT0C},
  {CentMultV0M, MultSourceV0M},
  {CentMultCL0, MultSourceT0C}, /* TODO: for Run1,2 */
  {CentMultCL1, MultSourceT0C}, /* TODO: for Run1,2 */
  {CentMultFV0A, MultSourceV0A},
  {CentMultFT0M, MultSourceT0M},
  {CentMultFT0A, MultSourceT0A},
  {CentMultFT0C, MultSourceT0C},
  {CentMultNTPV, MultSourcePvContributors}};

/// \std::vector<std::map> multiplicitySourceExternalNamesMap
/// \brief maps internal multiplicity source to external names for the LHC runs
static const std::vector<std::map<int, std::string_view>> multiplicitySourceExternalNamesMap{
  /* Run 1 and Run 2 */
  {
    {MultSourceT0A, "T0A multiplicity"},
    {MultSourceT0C, "T0C multiplicity"},
    {MultSourceT0M, "T0M multiplicity"},
    {MultSourceV0A, "V0A multiplicity"},
    {MultSourceV0C, "V0C multiplicity"},
    {MultSourceV0M, "V0M multiplicity"},
    {MultSourceNtracks, "Global tracks"},
    {MultSourcePvContributors, "PV contributors"}},
  /* Run 3 */
  {
    {MultSourceT0A, "FT0A multiplicity"},
    {MultSourceT0C, "FT0C multiplicity"},
    {MultSourceT0M, "FT0M multiplicity"},
    {MultSourceV0A, "FV0A multiplicity"},
    {MultSourceV0C, "WRONG SOURCE"},
    {MultSourceV0M, "FV0M multiplicity"},
    {MultSourceNtracks, "Global tracks"},
    {MultSourcePvContributors, "PV contributors"}}};

/// \std::map multiplicitySourceConfigNamesMap
/// \brief maps internal multiplicity source to external configuration names
/// At configuration time neither the system nor the lhc run is known
static const std::map<int, std::string_view> multiplicitySourceConfigNamesMap{
  {MultSourceT0A, "FT0A (T0A)"},
  {MultSourceT0C, "FT0C (T0C)"},
  {MultSourceT0M, "FT0M (T0M)"},
  {MultSourceV0A, "FV0A (V0A)"},
  {MultSourceV0C, "WRONG (V0C)"},
  {MultSourceV0M, "FV0M (V0M)"},
  {MultSourceNtracks, "Global tracks"},
  {MultSourcePvContributors, "PV contributors"}};

/// \enum CentMultCorrelationsParams
/// \brief internal codes for the supported parameters for centrality/multiplicity correlations exclusion cuts
enum CentMultCorrelationsParams {
  CentMultCorrelationsMT0A = 0,  ///< multiplicity from T0A
  CentMultCorrelationsMT0C,      ///< multiplicity from T0C
  CentMultCorrelationsMT0M,      ///< multiplicity from T0M
  CentMultCorrelationsMV0A,      ///< multiplicity from V0A
  CentMultCorrelationsMV0C,      ///< multiplicity from V0C (only Run 1 & Run 2)
  CentMultCorrelationsMV0M,      ///< multiplicity from V0M
  CentMultCorrelationsMNGLTRK,   ///< multiplicity from number of global tracks
  CentMultCorrelationsMNPVC,     ///< multiplicity from number of PV contributors
  CentMultCorrelationsCT0A,      ///< centrality from T0A
  CentMultCorrelationsCT0C,      ///< centrality from T0C
  CentMultCorrelationsCT0M,      ///< centrality from T0M
  CentMultCorrelationsCV0A,      ///< centrality from V0A
  CentMultCorrelationsCNTPV,     ///< centrality from number of PV contributors
  CentMultCorrelationsNOOFPARAMS ///< the number of parameters supported
};

/// @brief prefix increment operator
/// @param ipar value
/// @return the incremented value
inline CentMultCorrelationsParams& operator++(CentMultCorrelationsParams& ipar)
{
  return ipar = static_cast<CentMultCorrelationsParams>(static_cast<int>(ipar) + 1);
}

/// @brief postfix increment operator
/// @param ipar the value
/// @param empty
/// @return the same value
inline CentMultCorrelationsParams operator++(CentMultCorrelationsParams& ipar, int)
{
  CentMultCorrelationsParams iparTmp(ipar);
  ++ipar;
  return iparTmp;
}

/// \std::map centMultCorrelationsParamsMap
/// \brief maps centrality/multiplicity correlations parameters names to internal codes
static const std::map<std::string_view, CentMultCorrelationsParams> centMultCorrelationsParamsMap{
  {"MT0A", CentMultCorrelationsMT0A},
  {"MT0C", CentMultCorrelationsMT0C},
  {"MT0M", CentMultCorrelationsMT0M},
  {"MV0A", CentMultCorrelationsMV0A},
  {"MV0C", CentMultCorrelationsMV0C},
  {"MV0M", CentMultCorrelationsMV0M},
  {"MNGLTRK", CentMultCorrelationsMNGLTRK},
  {"MNPVC", CentMultCorrelationsMNPVC},
  {"CT0A", CentMultCorrelationsCT0A},
  {"CT0C", CentMultCorrelationsCT0C},
  {"CT0M", CentMultCorrelationsCT0M},
  {"CV0A", CentMultCorrelationsCV0A},
  {"CNTPV", CentMultCorrelationsCNTPV}};

/// \std::map centMultCorrelationsParamsNamesMap
/// \brief maps centrality/multiplicity correlations parameters internal codes to their external names
static const std::map<CentMultCorrelationsParams, std::string_view> centMultCorrelationsParamsNamesMap{
  {CentMultCorrelationsMT0A, "MT0A"},
  {CentMultCorrelationsMT0C, "MT0C"},
  {CentMultCorrelationsMT0M, "MT0M"},
  {CentMultCorrelationsMV0A, "MV0A"},
  {CentMultCorrelationsMV0C, "MV0C"},
  {CentMultCorrelationsMV0M, "MV0M"},
  {CentMultCorrelationsMNGLTRK, "MNGLTRK"},
  {CentMultCorrelationsMNPVC, "MNPVC"},
  {CentMultCorrelationsCT0A, "CT0A"},
  {CentMultCorrelationsCT0C, "CT0C"},
  {CentMultCorrelationsCT0M, "CT0M"},
  {CentMultCorrelationsCV0A, "CV0A"},
  {CentMultCorrelationsCNTPV, "CNTPV"}};

/// \enum TriggerSelectionTags
/// \brief The potential trigger tags to apply for event selection
enum TriggerSelectionTags {
  TriggSelNONE = 0,           ///< do not use trigger selection
  TriggSelMB,                 ///< Minimum bias trigger
  TriggSelNOSAMEBUNCHPUP,     ///< No same bunch pile up
  TriggSelNUMPVCONTRIBUTORS,  ///< Number of primary vertex contributors
  TriggSelVTXTOFMATCHED,      ///< at least one primary vertex contributor is matched to TOF
  TriggSelVTXTRDMATCHED,      ///< at least one primary vertex contributor is matched to TRD
  TriggSelNOCOLLINTRSTD,      ///< no other collision in standard time range gap
  TriggSelNOCOLLINROFSTD,     ///< no other collision in standard readout frame gap
  TriggSelISVERTEXITSTPC,     ///< primary vertex contributors are matched tracks ITS+TPC
  TriggSelISGOODZVTXFT0VSPV,  ///< vertex extracted from FT0 is compatible with the one from primary vertex contributors
  TriggSelGOODITSLAYER3,      ///< good the 3 ITS layer
  TriggSelGOODITSLAYER0123,   ///< check good the 0,1,2,and 3 ITS layers
  TriggSelGOODITSLAYERALL,    ///< check good all ITS layers
  TriggSelNOGOODITSLAYER3,    ///< check no good the  3 ITS layer
  TriggSelNOGOODITSLAYER0123, ///< check no good the 0,1,2,and 3 ITS layers
  TriggSelNOGOODITSLAYERALL,  ///< check no good all ITS layers
  TriggSelNOOFTRIGGERS        ///< number of triggers for event selection
};

/// \std::map triggerSelectionBitsMap
/// \brief maps trigger selection tags to internal trigger selection bits
static const std::map<std::string_view, int> triggerSelectionBitsMap{
  {"none", TriggSelNONE},
  {"mb", TriggSelMB},
  {"nosamebunchpup", TriggSelNOSAMEBUNCHPUP},
  {"numpvcontr", TriggSelNUMPVCONTRIBUTORS},
  {"vtxtofmatched", TriggSelVTXTOFMATCHED},
  {"vtxtrdmatched", TriggSelVTXTRDMATCHED},
  {"nocollintrstd", TriggSelNOCOLLINTRSTD},
  {"nocollinrofstd", TriggSelNOCOLLINROFSTD},
  {"isvtxitstpc", TriggSelISVERTEXITSTPC},
  {"isgoodvtxft0vspv", TriggSelISGOODZVTXFT0VSPV},
  {"gooditslayer3", TriggSelGOODITSLAYER3},
  {"gooditslayer0123", TriggSelGOODITSLAYER0123},
  {"gooditslayerall", TriggSelGOODITSLAYERALL},
  {"nogooditslayer3", TriggSelNOGOODITSLAYER3},
  {"nogooditslayer0123", TriggSelNOGOODITSLAYER0123},
  {"nogooditslayerall", TriggSelNOGOODITSLAYERALL}};

/// \std::map triggerSelectionExternalNamesMap
/// \brief maps trigger selection bits to external names
static const std::map<int, std::string_view> triggerSelectionExternalNamesMap{
  {TriggSelNONE, "none"},
  {TriggSelMB, "Sel8"}, ///< Sel8 includes kIsTriggerTVX, kNoTimeFrameBorder, and kNoITSROFrameBorder
  {TriggSelNOSAMEBUNCHPUP, "No same bunch pileup"},
  {TriggSelNUMPVCONTRIBUTORS, "Number PV contributors"},
  {TriggSelVTXTOFMATCHED, "PV contributor TOF matched"},
  {TriggSelVTXTRDMATCHED, "PV contributor TRD matched"},
  {TriggSelNOCOLLINTRSTD, "No coll in TR standard"},
  {TriggSelNOCOLLINROFSTD, "No coll in ROF standard"},
  {TriggSelISVERTEXITSTPC, "Vertex from ITS and TPC"},
  {TriggSelISGOODZVTXFT0VSPV, "Good vtx FT0 vs PV"},
  {TriggSelGOODITSLAYER3, "Good ITS layer 3"},
  {TriggSelGOODITSLAYER0123, "Good ITS layers 0,1,2,3"},
  {TriggSelGOODITSLAYERALL, "Good ITS layer all"},
  {TriggSelNOGOODITSLAYER3, "No good ITS layer 3"},
  {TriggSelNOGOODITSLAYER0123, "No good ITS layer 0,1,2,3"},
  {TriggSelNOGOODITSLAYERALL, "No good ITS layer all"}};

/// \enum OccupancyEstimationType
/// \brief The type of occupancy estimation
enum OccupancyEstimationType {
  OccupancyNOOCC = 0,     ///< do not use occupancy estimation
  OccupancyTRACKSOCC,     ///< occupancy estimated using tracks
  OccupancyFT0COCC,       ///< occupancy estimated using the FT0C
  OccupancyNOOFESTIMATORS ///< the number of occupancy estimators
};

/// \enum CollisionSelectionFlags
/// \brief The different criteria for selecting/rejecting collisions
enum CollisionSelectionFlags {
  CollSelIN = 0,           ///< new unhandled, yet, event
  CollSelMBBIT,            ///< minimum  bias
  CollSelINT7BIT,          ///< INT7 Run 1/2
  CollSelSEL7BIT,          ///< Sel7 Run 1/2
  CollSelTRIGGSELBIT,      ///< Accepted by trigger selection
  CollSelRCTBIT,           ///< Accetped by the RCT information
  CollSelOCCUPANCYBIT,     ///< occupancy within limits
  CollSelCENTRALITYBIT,    ///< centrality cut passed
  CollSelZVERTEXBIT,       ///< zvtx cut passed
  CollSelMULTCORRELATIONS, ///< multiplicities correlations passed
  CollSelSELECTED,         ///< the event has passed all selections
  CollSelNOOFFLAGS         ///< number of flags
};

constexpr std::bitset<32> CollSelACCEPTEDRUN3 = BIT(CollSelTRIGGSELBIT) | BIT(CollSelRCTBIT) | BIT(CollSelOCCUPANCYBIT) | BIT(CollSelCENTRALITYBIT) | BIT(CollSelZVERTEXBIT) | BIT(CollSelMULTCORRELATIONS);
constexpr std::bitset<32> CollSelPREMULTACCEPTEDRUN3 = BIT(CollSelTRIGGSELBIT) | BIT(CollSelRCTBIT) | BIT(CollSelOCCUPANCYBIT) | BIT(CollSelCENTRALITYBIT) | BIT(CollSelZVERTEXBIT);

/// \std::mag collisionSelectionExternalNamesMap
/// \brief maps collision selection bits to external names
static const std::map<int, std::string_view> collisionSelectionExternalNamesMap{
  {CollSelIN, "In"},
  {CollSelMBBIT, "MB"},
  {CollSelINT7BIT, "INT7"},
  {CollSelSEL7BIT, "Sel7"},
  {CollSelTRIGGSELBIT, "Trigger selection"},
  {CollSelRCTBIT, "RCT accepted"},
  {CollSelOCCUPANCYBIT, "Occupancy"},
  {CollSelCENTRALITYBIT, "Centrality"},
  {CollSelZVERTEXBIT, "z vertex"},
  {CollSelMULTCORRELATIONS, "Multiplicities correlations"},
  {CollSelSELECTED, "Selected"}};

/// \enum StrongDebugging
/// \brief Enable a per track information debugging. Only for local analyses
enum StrongDebugging {
  kNODEBUG = 0, ///< do not debug
  kDEBUG        ///< output debugging information on a per track basis to a text file
};

/// \enum TpcExclusionMethod
/// \brief Methods for excluding tracks witin the TPC
enum TpcExclusionMethod {
  kNOEXCLUSION = 0, ///< do not exclude tracks within the TPC
  kSTATIC,          ///< exclude tracks statically on the bins of the TPC sector borders; only valid if 72 bins and origin shifted by 0.5
  kDYNAMIC          ///< pT dependent exclusion matching the sector borders a la Alex Dobrin
};

//============================================================================================
// The debug output stream
//============================================================================================
std::ofstream debugstream;

//============================================================================================
// The overall minimum momentum
//============================================================================================
float overallminp = 0.0f;

//============================================================================================
// The collision selection and trigger selection flags and configuration objects
//============================================================================================
std::bitset<32> collisionFlags;
std::bitset<32> collisionSelectionFlags;
std::bitset<32> triggerFlags;
std::bitset<32> triggerSelectionFlags;

//============================================================================================
// The collision exclusion using correlations between multiplicity/centrality observables
//============================================================================================
bool useCentralityMultiplicityCorrelationsExclusion = false;
std::vector<float> collisionMultiplicityCentralityObservables = {};
std::vector<int> observableIndexForCentralityMultiplicityParameter = {};
TFormula* multiplicityCentralityCorrelationsExclusion = nullptr;

//============================================================================================
// The input data metadata access helper
//============================================================================================
o2::common::core::MetadataHelper metadataInfo;

//============================================================================================
// The RCT information access
//============================================================================================
bool useRctInformation = false;
o2::aod::rctsel::RCTFlagsChecker rctChecker;

//============================================================================================
// The DptDptFilter configuration objects
//============================================================================================
int ptbins = 18;
float ptlow = 0.2, ptup = 2.0;
int etabins = 16;
float etalow = -0.8, etaup = 0.8;
int zvtxbins = 40;
float zvtxlow = -10.0, zvtxup = 10.0;

/// \brief Relative tolerance, in bins, for a z vertex span to be a whole number of bins
inline constexpr float ZvtxBinningTolerance = 1e-4f;

/// \brief Whether a z vertex span is a whole number of bins of the given width
inline bool isWholeNoOfZvtxBins(float zvtxSpan, float zvtxBinWidth)
{
  float nbins = zvtxSpan / zvtxBinWidth;
  return std::fabs(nbins - std::round(nbins)) < ZvtxBinningTolerance;
}

/// \brief The number of z vertex bins of the given width in the range [zvtxmin, zvtxmax], which has to be a whole number of bins
inline int getZvtxNoOfBins(float zvtxmin, float zvtxmax, float zvtxBinWidth)
{
  if (!(zvtxBinWidth > 0.0f) || !(zvtxmin < zvtxmax) || !isWholeNoOfZvtxBins(zvtxmax - zvtxmin, zvtxBinWidth)) {
    LOGF(fatal, "The z vertex range [%.2f, %.2f] is not a whole number of %.2f cm bins", zvtxmin, zvtxmax, zvtxBinWidth);
  }
  return static_cast<int>(std::lround((zvtxmax - zvtxmin) / zvtxBinWidth));
}
int phibins = 72;
float philow = 0.0f;
float phiup = constants::math::TwoPI;
float phibinshift = 0.0f;

struct TpcExcludeTrack;             ///< forward declaration of the excluder object
bool onlyInOneSide = false;         ///< select only tracks that don't cross the TPC central membrane
extern TpcExcludeTrack tpcExcluder; ///< the TPC excluder object instance

/* selection criteria from PWGMM */
static constexpr int TrackTypePWGMM = 4;
// default quality criteria for tracks with ITS contribution
static constexpr o2::aod::track::TrackSelectionFlags::flagtype TrackSelectionITS =
  o2::aod::track::TrackSelectionFlags::kITSNCls | o2::aod::track::TrackSelectionFlags::kITSChi2NDF |
  o2::aod::track::TrackSelectionFlags::kITSHits;

// default quality criteria for tracks with TPC contribution
static constexpr o2::aod::track::TrackSelectionFlags::flagtype TrackSelectionTPC =
  o2::aod::track::TrackSelectionFlags::kTPCNCls |
  o2::aod::track::TrackSelectionFlags::kTPCCrossedRowsOverNCls |
  o2::aod::track::TrackSelectionFlags::kTPCChi2NDF;

// default standard DCA cuts
static constexpr o2::aod::track::TrackSelectionFlags::flagtype TrackSelectionDCA =
  o2::aod::track::TrackSelectionFlags::kDCAz | o2::aod::track::TrackSelectionFlags::kDCAxy;

struct DptDptTrackSelection {
  /* disable copying and assignment explicitly */
  DptDptTrackSelection(const DptDptTrackSelection&) = delete;
  DptDptTrackSelection& operator=(const DptDptTrackSelection&) = delete;

  DptDptTrackSelection(TrackSelection* stdTs, TList* outputList, const char* name) : stdTrackSelection(stdTs), passedHistogram(new TH1F(name, name, ptbins, ptlow, ptup))
  {

    outputList->Add(passedHistogram);
  }
  DptDptTrackSelection(TrackSelection* stdTs, std::function<float(float)> ptDepCut, TList* outputList, const char* name)
    : stdTrackSelection(stdTs),
      maxDcazPtDep(std::move(ptDepCut)),
      passedHistogram(new TH1F(name, name, ptbins, ptlow, ptup))
  {

    outputList->Add(passedHistogram);
  }
  void setMaxDcaXY(float max)
  {
    maxDCAxy = max;
    stdTrackSelection->SetMaxDcaXY(max);
  }
  void setMaxDcaZ(float max)
  {
    maxDCAz = max;
    stdTrackSelection->SetMaxDcaZ(max);
  }
  void setMaxDcazPtDep(std::function<float(float)> ptDepCut)
  {
    maxDcazPtDep = std::move(ptDepCut);
  }
  void setRequirePvContributor(bool pvc = true)
  {
    requirePvContributor = pvc;
  }

  /// \brief Whether the track is selected, filling the histogram of the selected tracks
  template <typename TrackObject>
  bool isSelected(TrackObject const& track) const
  {
    if (passes(track)) {
      passedHistogram->Fill(track.pt());
      return true;
    }
    return false;
  }

  /// \brief Whether the track passes the selection, without filling any histogram
  template <typename TrackObject>
  bool passes(TrackObject const& track) const
  {
    if (stdTrackSelection->IsSelected(track)) {
      auto checkDca2Dcut = [&](auto const& track) {
        if (dca2Dcut) {
          if (track.dcaXY() * track.dcaXY() / maxDCAxy / maxDCAxy + track.dcaZ() * track.dcaZ() / maxDCAz / maxDCAz > 1) {
            return false;
          } else {
            return true;
          }
        } else {
          return true;
        }
      };
      auto checkDcaZcut = [&](auto const& track) {
        return ((maxDcazPtDep) ? std::fabs(track.dcaZ()) <= maxDcazPtDep(track.pt()) : true);
      };

      /* tight pT dependent DCAz cut */
      if (!checkDcaZcut(track)) {
        return false;
      }
      /* 2D DCA xy-o-z cut */
      if (!checkDca2Dcut(track)) {
        return false;
      }
      /* primary vertex contributor */
      if (requirePvContributor) {
        if (!track.isPVContributor()) {
          return false;
        }
      }
      return true;
    } else {
      return false;
    }
  }

  /// \brief The track filters of a track type, with the given tuning
  /// \param nameSuffix appended to the names of the filters histograms: empty for the default track type selection
  static std::vector<DptDptTrackSelection*> createTrackFilters(int trackType, TrackSelectionTuneCfg const& tune, TList* outputList, std::string const& nameSuffix)
  {
    std::vector<DptDptTrackSelection*> trackFilters;
    auto addTrackFilter = [&trackFilters](auto filter) {
      trackFilters.push_back(filter);
    };
    auto filterName = [&nameSuffix](const char* name) {
      return std::string(name) + nameSuffix;
    };
    auto highQualityTpcTrack = [](TList* outList, const char* name) {
      DptDptTrackSelection* tpcTrack = new DptDptTrackSelection(new TrackSelection(getGlobalTrackSelection()), outList, name);
      tpcTrack->stdTrackSelection->ResetITSRequirements();
      tpcTrack->stdTrackSelection->SetRequireITSRefit(false);
      tpcTrack->stdTrackSelection->SetMinNClustersTPC(120);
      tpcTrack->stdTrackSelection->SetMaxTPCFractionSharedCls(0.2f);
      return tpcTrack;
    };
    auto highQualityItsOnlyTrack = [](TList* outList, const char* name) {
      DptDptTrackSelection* itsTrack = new DptDptTrackSelection(new TrackSelection(), [](float pt) { return 0.004f + 0.013f / pt; }, outList, name);
      itsTrack->stdTrackSelection->SetTrackType(o2::aod::track::TrackTypeEnum::Track);
      itsTrack->stdTrackSelection->SetRequireITSRefit(true);
      itsTrack->stdTrackSelection->SetRequireHitsInITSLayers(2, {0, 1, 2});
      itsTrack->stdTrackSelection->SetMaxChi2PerClusterITS(36.0f);
      itsTrack->stdTrackSelection->SetMaxDcaXYPtDep([](float pt) { return 0.004f + 0.013f / pt; });
      return itsTrack;
    };
    switch (trackType) {
      case 1: { /* Run2 global track */
        DptDptTrackSelection* globalRun2 = new DptDptTrackSelection(new TrackSelection(getGlobalTrackSelection()), outputList, filterName("TType1Global").c_str());
        globalRun2->stdTrackSelection->SetTrackType(o2::aod::track::Run2Track); // Run 2 track asked by default
        globalRun2->stdTrackSelection->SetMaxChi2PerClusterTPC(2.5f);
        DptDptTrackSelection* globalSDDRun2 = new DptDptTrackSelection(new TrackSelection(getGlobalTrackSelectionSDD()), outputList, filterName("TType1Sdd").c_str());
        globalSDDRun2->stdTrackSelection->SetTrackType(o2::aod::track::Run2Track); // Run 2 track asked by default
        globalSDDRun2->stdTrackSelection->SetMaxChi2PerClusterTPC(2.5f);
        addTrackFilter(globalRun2);
        addTrackFilter(globalSDDRun2);
      } break;
      case 3: { /* Run3 track */
        DptDptTrackSelection* globalRun3 = new DptDptTrackSelection(new TrackSelection(getGlobalTrackSelection()), outputList, filterName("TType3Global").c_str());
        globalRun3->stdTrackSelection->SetTrackType(o2::aod::track::TrackTypeEnum::Track);
        globalRun3->stdTrackSelection->ResetITSRequirements();
        globalRun3->stdTrackSelection->SetRequireHitsInITSLayers(1, {0, 1, 2});
        DptDptTrackSelection* globalSDDRun3 = new DptDptTrackSelection(new TrackSelection(getGlobalTrackSelection()), outputList, filterName("TType3Sdd").c_str());
        globalSDDRun3->stdTrackSelection->SetTrackType(o2::aod::track::TrackTypeEnum::Track);
        globalSDDRun3->stdTrackSelection->ResetITSRequirements();
        globalSDDRun3->stdTrackSelection->SetRequireNoHitsInITSLayers({0, 1, 2});
        globalSDDRun3->stdTrackSelection->SetRequireHitsInITSLayers(1, {3});
        addTrackFilter(globalRun3);
        addTrackFilter(globalSDDRun3);
      } break;
      case 5: { /* Run2 TPC only track */
        DptDptTrackSelection* tpcOnly = new DptDptTrackSelection(new TrackSelection, outputList, filterName("TType5").c_str());
        tpcOnly->stdTrackSelection->SetTrackType(o2::aod::track::Run2Track); // Run 2 track asked by default
        tpcOnly->stdTrackSelection->SetMinNClustersTPC(50);
        tpcOnly->stdTrackSelection->SetMaxChi2PerClusterTPC(4);
        tpcOnly->setMaxDcaZ(3.2f);
        tpcOnly->setMaxDcaXY(2.4f);
        tpcOnly->dca2Dcut = true;
        addTrackFilter(tpcOnly);
      } break;
      case 7: { /* Run3 TPC only track */
        DptDptTrackSelection* tpcOnly = new DptDptTrackSelection(new TrackSelection, outputList, filterName("TType7").c_str());
        tpcOnly->stdTrackSelection->SetTrackType(o2::aod::track::TrackTypeEnum::Track);
        tpcOnly->stdTrackSelection->SetMinNClustersTPC(50);
        tpcOnly->stdTrackSelection->SetMaxChi2PerClusterTPC(4);
        tpcOnly->setMaxDcaZ(3.2f);
        tpcOnly->setMaxDcaXY(2.4f);
        tpcOnly->dca2Dcut = true;
        addTrackFilter(tpcOnly);
      } break;
      case 10: { /* Run3 track primary vertex contributor */
        DptDptTrackSelection* globalRun3 = new DptDptTrackSelection(new TrackSelection(getGlobalTrackSelection()), outputList, filterName("TType10Global").c_str());
        globalRun3->stdTrackSelection->SetTrackType(o2::aod::track::TrackTypeEnum::Track);
        globalRun3->stdTrackSelection->ResetITSRequirements();
        globalRun3->stdTrackSelection->SetRequireHitsInITSLayers(1, {0, 1, 2});
        globalRun3->setRequirePvContributor(true);
        DptDptTrackSelection* globalSDDRun3 = new DptDptTrackSelection(new TrackSelection(getGlobalTrackSelection()), outputList, filterName("TType10Sdd").c_str());
        globalSDDRun3->stdTrackSelection->SetTrackType(o2::aod::track::TrackTypeEnum::Track);
        globalSDDRun3->stdTrackSelection->ResetITSRequirements();
        globalSDDRun3->stdTrackSelection->SetRequireNoHitsInITSLayers({0, 1, 2});
        globalSDDRun3->stdTrackSelection->SetRequireHitsInITSLayers(1, {3});
        globalSDDRun3->setRequirePvContributor(true);
        addTrackFilter(globalRun3);
        addTrackFilter(globalSDDRun3);
      } break;
      case 30: { /* Run 3 default global track: kAny on 3 IB layers of ITS */
        addTrackFilter(new DptDptTrackSelection(new TrackSelection(getGlobalTrackSelectionRun3ITSMatch(TrackSelection::GlobalTrackRun3ITSMatching::Run3ITSibAny, TrackSelection::GlobalTrackRun3DCAxyCut::Default)), outputList, filterName("TType30").c_str()));
      } break;
      case 31: { /* Run 3 global track: kTwo on 3 IB layers of ITS */
        addTrackFilter(new DptDptTrackSelection(new TrackSelection(getGlobalTrackSelectionRun3ITSMatch(TrackSelection::GlobalTrackRun3ITSMatching::Run3ITSibTwo, TrackSelection::GlobalTrackRun3DCAxyCut::Default)), outputList, filterName("TType31").c_str()));
      } break;
      case 32: { /* Run 3 global track: kAny on all 7 layers of ITS */
        addTrackFilter(new DptDptTrackSelection(new TrackSelection(getGlobalTrackSelectionRun3ITSMatch(TrackSelection::GlobalTrackRun3ITSMatching::Run3ITSallAny, TrackSelection::GlobalTrackRun3DCAxyCut::Default)), outputList, filterName("TType32").c_str()));
      } break;
      case 33: { /* Run 3 global track: kAll on all 7 layers of ITS */
        addTrackFilter(new DptDptTrackSelection(new TrackSelection(getGlobalTrackSelectionRun3ITSMatch(TrackSelection::GlobalTrackRun3ITSMatching::Run3ITSall7Layers, TrackSelection::GlobalTrackRun3DCAxyCut::Default)), outputList, filterName("TType33").c_str()));
      } break;
      case 40: { /* Run 3 global track: kAny on 3 IB layers of ITS, tighter DCAxy */
        addTrackFilter(new DptDptTrackSelection(new TrackSelection(getGlobalTrackSelectionRun3ITSMatch(TrackSelection::GlobalTrackRun3ITSMatching::Run3ITSibAny, TrackSelection::GlobalTrackRun3DCAxyCut::ppPass3)), outputList, filterName("TType40").c_str()));
      } break;
      case 41: { /* Run 3 global track: kTwo on 3 IB layers of ITS, tighter DCAxy */
        addTrackFilter(new DptDptTrackSelection(new TrackSelection(getGlobalTrackSelectionRun3ITSMatch(TrackSelection::GlobalTrackRun3ITSMatching::Run3ITSibTwo, TrackSelection::GlobalTrackRun3DCAxyCut::ppPass3)), outputList, filterName("TType41").c_str()));
      } break;
      case 42: { /* Run 3 global track: kAny on all 7 layers of ITS, tighter DCAxy */
        addTrackFilter(new DptDptTrackSelection(new TrackSelection(getGlobalTrackSelectionRun3ITSMatch(TrackSelection::GlobalTrackRun3ITSMatching::Run3ITSallAny, TrackSelection::GlobalTrackRun3DCAxyCut::ppPass3)), outputList, filterName("TType42").c_str()));
      } break;
      case 43: { /* Run 3 global track: kAll on all 7 layers of ITS, tighter DCAxy */
        addTrackFilter(new DptDptTrackSelection(new TrackSelection(getGlobalTrackSelectionRun3ITSMatch(TrackSelection::GlobalTrackRun3ITSMatching::Run3ITSall7Layers, TrackSelection::GlobalTrackRun3DCAxyCut::ppPass3)), outputList, filterName("TType43").c_str()));
      } break;
      case 50: { /* Run 3 global track: kAny on 3 IB layers of ITS, tighter DCAxy, tighter pT dep DCAz */
        addTrackFilter(new DptDptTrackSelection(new TrackSelection(getGlobalTrackSelectionRun3ITSMatch(TrackSelection::GlobalTrackRun3ITSMatching::Run3ITSibAny, TrackSelection::GlobalTrackRun3DCAxyCut::ppPass3)), [](float pt) { return 0.004f + 0.013f / pt; }, outputList, filterName("TType50").c_str()));
      } break;
      case 51: { /* Run 3 global track: kTwo on 3 IB layers of ITS, tighter DCAxy, tighter pT dep DCAz */
        addTrackFilter(new DptDptTrackSelection(new TrackSelection(getGlobalTrackSelectionRun3ITSMatch(TrackSelection::GlobalTrackRun3ITSMatching::Run3ITSibTwo, TrackSelection::GlobalTrackRun3DCAxyCut::ppPass3)), [](float pt) { return 0.004f + 0.013f / pt; }, outputList, filterName("TType51").c_str()));
      } break;
      case 52: { /* Run 3 global track: kAny on all 7 layers of ITS, tighter DCAxy, tighter pT dep DCAz */
        addTrackFilter(new DptDptTrackSelection(new TrackSelection(getGlobalTrackSelectionRun3ITSMatch(TrackSelection::GlobalTrackRun3ITSMatching::Run3ITSallAny, TrackSelection::GlobalTrackRun3DCAxyCut::ppPass3)), [](float pt) { return 0.004f + 0.013f / pt; }, outputList, filterName("TType52").c_str()));
      } break;
      case 53: { /* Run 3 global track: kAll on all 7 layers of ITS, tighter DCAxy, tighter pT dep DCAz */
        addTrackFilter(new DptDptTrackSelection(new TrackSelection(getGlobalTrackSelectionRun3ITSMatch(TrackSelection::GlobalTrackRun3ITSMatching::Run3ITSall7Layers, TrackSelection::GlobalTrackRun3DCAxyCut::ppPass3)), [](float pt) { return 0.004f + 0.013f / pt; }, outputList, filterName("TType53").c_str()));
      } break;
      case 60: { /* Run 3 global track: kAny on 3 IB layers of ITS, tighter DCAxy, tighter pT dep DCAz, plus TPC+TOF only tracks */
        addTrackFilter(new DptDptTrackSelection(new TrackSelection(getGlobalTrackSelectionRun3ITSMatch(TrackSelection::GlobalTrackRun3ITSMatching::Run3ITSibAny, TrackSelection::GlobalTrackRun3DCAxyCut::ppPass3)), [](float pt) { return 0.004f + 0.013f / pt; }, outputList, filterName("TType60Global").c_str()));
        addTrackFilter(highQualityTpcTrack(outputList, filterName("TType60Tpc").c_str()));
      } break;
      case 61: { /* Run 3 global track: kTwo on 3 IB layers of ITS, tighter DCAxy, tighter pT dep DCAz, plus TPC+TOF only tracks */
        addTrackFilter(new DptDptTrackSelection(new TrackSelection(getGlobalTrackSelectionRun3ITSMatch(TrackSelection::GlobalTrackRun3ITSMatching::Run3ITSibTwo, TrackSelection::GlobalTrackRun3DCAxyCut::ppPass3)), [](float pt) { return 0.004f + 0.013f / pt; }, outputList, filterName("TType61Global").c_str()));
        addTrackFilter(highQualityTpcTrack(outputList, filterName("TType61Tpc").c_str()));
      } break;
      case 62: { /* Run 3 global track: kAny on all 7 layers of ITS, tighter DCAxy, tighter pT dep DCAz, plus TPC+TOF only tracks */
        addTrackFilter(new DptDptTrackSelection(new TrackSelection(getGlobalTrackSelectionRun3ITSMatch(TrackSelection::GlobalTrackRun3ITSMatching::Run3ITSallAny, TrackSelection::GlobalTrackRun3DCAxyCut::ppPass3)), [](float pt) { return 0.004f + 0.013f / pt; }, outputList, filterName("TType62Global").c_str()));
        addTrackFilter(highQualityTpcTrack(outputList, filterName("TType62Tpc").c_str()));
      } break;
      case 63: { /* Run 3 global track: kAll on all 7 layers of ITS, tighter DCAxy, tighter pT dep DCAz, plus TPC+TOF only tracks */
        addTrackFilter(new DptDptTrackSelection(new TrackSelection(getGlobalTrackSelectionRun3ITSMatch(TrackSelection::GlobalTrackRun3ITSMatching::Run3ITSall7Layers, TrackSelection::GlobalTrackRun3DCAxyCut::ppPass3)), [](float pt) { return 0.004f + 0.013f / pt; }, outputList, filterName("TType63Global").c_str()));
        addTrackFilter(highQualityTpcTrack(outputList, filterName("TType63Tpc").c_str()));
      } break;
      case 70: { /* Run 3 global track: kAny on 3 IB layers of ITS, tighter DCAxy, tighter pT dep DCAz, plus ITS only tracks */
        addTrackFilter(new DptDptTrackSelection(new TrackSelection(getGlobalTrackSelectionRun3ITSMatch(TrackSelection::GlobalTrackRun3ITSMatching::Run3ITSibAny, TrackSelection::GlobalTrackRun3DCAxyCut::ppPass3)), [](float pt) { return 0.004f + 0.013f / pt; }, outputList, filterName("TType70Global").c_str()));
        addTrackFilter(highQualityItsOnlyTrack(outputList, filterName("TType70Its").c_str()));
      } break;
      case 71: { /* Run 3 global track: kTwo on 3 IB layers of ITS, tighter DCAxy, tighter pT dep DCAz, plus ITS only tracks */
        addTrackFilter(new DptDptTrackSelection(new TrackSelection(getGlobalTrackSelectionRun3ITSMatch(TrackSelection::GlobalTrackRun3ITSMatching::Run3ITSibTwo, TrackSelection::GlobalTrackRun3DCAxyCut::ppPass3)), [](float pt) { return 0.004f + 0.013f / pt; }, outputList, filterName("TType71Global").c_str()));
        addTrackFilter(highQualityItsOnlyTrack(outputList, filterName("TType71Its").c_str()));
      } break;
      case 72: { /* Run 3 global track: kAny on all 7 layers of ITS, tighter DCAxy, tighter pT dep DCAz, plus ITS only tracks */
        addTrackFilter(new DptDptTrackSelection(new TrackSelection(getGlobalTrackSelectionRun3ITSMatch(TrackSelection::GlobalTrackRun3ITSMatching::Run3ITSallAny, TrackSelection::GlobalTrackRun3DCAxyCut::ppPass3)), [](float pt) { return 0.004f + 0.013f / pt; }, outputList, filterName("TType72Global").c_str()));
        addTrackFilter(highQualityItsOnlyTrack(outputList, filterName("TType72Its").c_str()));
      } break;
      case 73: { /* Run 3 global track: kAll on all 7 layers of ITS, tighter DCAxy, tighter pT dep DCAz, plus ITS only tracks */
        addTrackFilter(new DptDptTrackSelection(new TrackSelection(getGlobalTrackSelectionRun3ITSMatch(TrackSelection::GlobalTrackRun3ITSMatching::Run3ITSall7Layers, TrackSelection::GlobalTrackRun3DCAxyCut::ppPass3)), [](float pt) { return 0.004f + 0.013f / pt; }, outputList, filterName("TType73Global").c_str()));
        addTrackFilter(highQualityItsOnlyTrack(outputList, filterName("TType73Its").c_str()));
      } break;
      default:
        break;
    }
    if (tune.mUseIt) {
      for (auto const& filter : trackFilters) {
        if (tune.mUseITSclusters) {
          filter->stdTrackSelection->ResetITSRequirements();
          filter->stdTrackSelection->SetRequireHitsInITSLayers(1, {0, 1, 2});
          filter->stdTrackSelection->SetMinNClustersITS(tune.mITSclusters);
        }
        if (tune.mUseTPCclusters) {
          filter->stdTrackSelection->SetMinNClustersTPC(tune.mTPCclusters);
        }
        if (tune.mUseTPCxRows) {
          filter->stdTrackSelection->SetMinNCrossedRowsTPC(tune.mTPCxRows);
        }
        if (tune.mUseTPCXRoFClusters) {
          filter->stdTrackSelection->SetMinNCrossedRowsOverFindableClustersTPC(tune.mTPCXRoFClusters);
        }
        if (tune.mUseDCAxy) {
          /* DCAxy is tricky due to how the pT dependence is implemented */
          filter->stdTrackSelection->SetMaxDcaXYPtDep([maxDcaXY = tune.mDCAxy](float) { return maxDcaXY; });
          filter->setMaxDcaXY(tune.mDCAxy);
        }
        if (tune.mUseDCAz) {
          /* DCAz is tricky due to how the pT dependence is implemented */
          filter->setMaxDcazPtDep([maxDcaZ = tune.mDCAz](float) { return maxDcaZ; });
          filter->setMaxDcaZ(tune.mDCAz);
        }
        if (tune.mUseFractionTpcSharedClusters) {
          filter->stdTrackSelection->SetMaxTPCFractionSharedCls(tune.mFractionTpcSharedClusters);
        }
      }
    }
    return trackFilters;
  }

  float maxDCAxy = 1e6;
  float maxDCAz = 1e6;
  TrackSelection* stdTrackSelection = nullptr;
  std::function<float(float)> maxDcazPtDep;
  TH1* passedHistogram = nullptr;
  bool dca2Dcut = false;
  bool requirePvContributor = false;
};

SystemType fSystem = SystemNoSystem;
MultRunType fLhcRun = MultRunRUN1RUN2;
DataType fDataType = kData;
OccupancyEstimationType fOccupancyEstimation = OccupancyNOOCC; /* the occupancy estimator to use */

float fMinOccupancy = 0.0f; /* the minimum allowed occupancy */
float fMaxOccupancy = 1e6f; /* the maximum allowed occupancy */

/* adaptations for the pp nightly checks */
analysis::CheckRangeCfg traceDCAOutliers;
bool traceOutOfSpeciesParticles = false;
int recoIdMethod = 0;
float particleMaxDCAxy = 999.9f;
float particleMaxDCAZ = 999.9f;
bool traceCollId0 = false;

inline TList* getCCDBInput(const auto& ccdb, const char* ccdbpath, const char* ccdbdate, bool periodInPath = false, const std::string& suffix = "")
{
  std::tm cfgtm = {};
  std::stringstream ss(ccdbdate);
  ss >> std::get_time(&cfgtm, "%Y%m%d");
  cfgtm.tm_hour = 12;
  int64_t timestamp = std::mktime(&cfgtm) * 1000;

  auto cleanPeriod = [](const auto& str) {
    std::string tmpStr = str;
    size_t pos = tmpStr.find('_');
    if (pos != std::string::npos) {
      tmpStr.erase(pos);
    }
    return tmpStr;
  };

  std::string actualPeriod;
  if (fDataType != kOnTheFly) {
    actualPeriod = cleanPeriod(metadataInfo.get("LPMProductionTag"));
  } else {
    actualPeriod = suffix;
  }
  std::string actualPath = ccdbpath;
  if (periodInPath) {
    actualPath = actualPath + "/" + actualPeriod;
  }
  if (fDataType != kOnTheFly) {
    if (suffix.length() > 0) {
      actualPeriod = actualPeriod + "_" + suffix;
    }
  }

  TList* lst = nullptr;
  std::map<std::string, std::string> metadata{{"Period", actualPeriod}};
  lst = ccdb->template getSpecific<TList>(actualPath, timestamp, metadata);
  if (lst != nullptr) {
    LOGF(info, "Correctly loaded CCDB input object");
  } else {
    LOGF(error, "CCDB input object could not be loaded");
  }
  return lst;
}

inline std::bitset<32> getTriggerSelection(std::string_view const& triggstr)
{
  std::bitset<32> flags;

  auto split = [](const auto s) {
    std::vector<std::string_view> tokens;
    std::string_view token;

    size_t posStart = 0;
    size_t posEnd = 0;
    while ((posEnd = s.find("+", posStart)) != std::string_view::npos) {
      token = s.substr(posStart, posEnd - posStart);
      posStart = posEnd + 1;
      tokens.push_back(token);
    }
    tokens.push_back(s.substr(posStart));
    return tokens;
  };

  std::vector<std::string_view> tags = split(triggstr);

  for (const auto& tag : tags) {
    if (triggerSelectionBitsMap.contains(tag)) {
      flags.set(triggerSelectionBitsMap.at(tag), true);
    } else {
      LOGF(fatal, "Wrong trigger selection tag: %s", tag.data());
    }
  }
  return flags;
}

inline SystemType getSystemType(auto const& periodsForSysType)
{
  if (fDataType != kOnTheFly) {
    auto period = metadataInfo.get("LPMProductionTag");
    auto anchoredPeriod = metadataInfo.get("AnchorProduction");
    bool checkAnchor = anchoredPeriod.length() > 0;

    for (SystemType sT = SystemNoSystem; sT < SystemNoOfSystems; ++sT) {
      const std::string& periods = periodsForSysType[static_cast<int>(sT)][0];
      auto contains = [periods](auto const& period) {
        if (periods.find(period) != std::string::npos) {
          return true;
        }
        return false;
      };
      if (periods.length() > 0) {
        if (contains(period) || (checkAnchor && contains(anchoredPeriod))) {
          LOGF(info, "DptDptCorrelations::getSystemType(). Assigned system type %s for period %s", systemExternalNamesMap.at(static_cast<int>(sT)).data(), period.c_str());
          return sT;
        }
      }
    }
    LOGF(fatal, "DptDptCorrelations::getSystemType(). No system type for period: %s", period.c_str());
    return SystemPbPb;
  } else {
    return SystemNeNeRun3;
  }
}

/// \brief Type of data according to the configuration string
/// \param datastr The data type configuration string
/// \return Internal code for the passed kind of data string
inline DataType getDataType(std::string const& datastr)
{
  /* we have to figure out how extract the type of data*/
  if (datastr.empty() || (datastr == "data")) {
    return kData;
  } else if (datastr == "datanoevsel") {
    return kDataNoEvtSel;
  } else if (datastr == "MC") {
    return kMC;
  } else if (datastr == "FastMC") {
    return kFastMC;
  } else if (datastr.starts_with("OnTheFlyMC")) {
    return kOnTheFly;
  } else {
    LOGF(fatal, "DptDptCorrelations::getDataType(). Wrong type of dat: %d", datastr.c_str());
  }
  return kData;
}

inline CentMultEstimatorType getCentMultEstimator(std::string_view const& datastr)
{
  if (estimatorInternalCodesMap.contains(datastr)) {
    return static_cast<CentMultEstimatorType>(estimatorInternalCodesMap.at(datastr));
  } else {
    LOGF(fatal, "Centrality/Multiplicity estimator %s not supported yet", datastr.data());
  }
  return CentMultNOCM;
}

inline std::string_view getCentMultEstimatorName(CentMultEstimatorType est)
{
  if (estimatorExternalNamesMap.contains(est)) {
    return estimatorExternalNamesMap.at(est);
  } else {
    LOGF(fatal, "Centrality/Multiplicity estimator %d not supported yet", static_cast<int>(est));
  }
  return "WRONG";
}

inline OccupancyEstimationType getOccupancyEstimator(const std::string_view& estimator)
{
  if (estimator == "None") {
    return OccupancyNOOCC;
  } else if (estimator == "Tracks") {
    return OccupancyTRACKSOCC;
  } else if (estimator == "FT0C") {
    return OccupancyFT0COCC;
  } else {
    LOGF(fatal, "Occupancy estimator %s not supported yet", estimator.data());
    return OccupancyNOOCC;
  }
}

/// @brief  gets the exclusion formula from the corresponding expression and initializes the exclusion machinery
/// @param  std::string_view with the formula expression
/// @return the expression TFormula
inline TFormula* getExclusionFormula(std::string_view formula)
{
  collisionMultiplicityCentralityObservables.resize(CentMultCorrelationsNOOFPARAMS);
  if (formula.length() != 0) {
    useCentralityMultiplicityCorrelationsExclusion = true;
    TFormula* f = new TFormula("Exclussion expression", formula.data());
    int nParameters = f->GetNpar();
    observableIndexForCentralityMultiplicityParameter.resize(nParameters);
    LOGF(info, "Configuring outliers exclusion with the formula %s which has %d parameters", formula.data(), nParameters);
    for (int iPar = 0; iPar < nParameters; ++iPar) {
      if (centMultCorrelationsParamsMap.contains(std::string(f->GetParName(iPar)))) {
        observableIndexForCentralityMultiplicityParameter[iPar] = centMultCorrelationsParamsMap.at(std::string(f->GetParName(iPar)));
        LOGF(info, "\tAssigned observable %s with index %d to the parameter %s with parameter index %d", centMultCorrelationsParamsNamesMap.at(centMultCorrelationsParamsMap.at(std::string(f->GetParName(iPar)))).data(), static_cast<int>(centMultCorrelationsParamsMap.at(std::string(f->GetParName(iPar)))), f->GetParName(iPar), iPar);
      } else {
        LOGF(fatal, "Exclusion expression contains parameter %s which is still not supported. Please, fix it!", f->GetParName(iPar));
      }
    }
    return f;
  } else {
    useCentralityMultiplicityCorrelationsExclusion = false;
    return nullptr;
  }
}

//////////////////////////////////////////////////////////////////////////////////
/// Trigger selection
//////////////////////////////////////////////////////////////////////////////////

/// \brief Trigger selection for reconstructed and detector level collision tables
template <typename CollisionObject>
inline bool triggerSelectionReco(CollisionObject const& collision)
{
  bool trigsel = false;
  switch (fSystem) {
    case SystemPp:
    case SystemPPb:
    case SystemPbp:
    case SystemPbPb:
    case SystemXeXe:
      if (triggerSelectionFlags.test(TriggSelMB)) {
        switch (fDataType) {
          case kData:
            if (collision.alias_bit(kINT7)) {
              collisionFlags.set(CollSelINT7BIT);
              if (collision.sel7()) {
                trigsel = true;
                collisionFlags.set(CollSelSEL7BIT);
              }
            }
            break;
          case kMC:
            if (collision.sel7()) {
              trigsel = true;
              collisionFlags.set(CollSelSEL7BIT);
            }
            break;
          default:
            collisionFlags.set(CollSelMBBIT);
            trigsel = true;
            break;
        }
      } else if (triggerSelectionFlags.test(TriggSelNONE)) {
        trigsel = true;
      }
      break;
    case SystemPpRun3:
    case SystemPbPbRun3:
    case SystemNeNeRun3:
    case SystemPORun3:
    case SystemOORun3: {
      auto setTriggerFlags = [](auto& flags, auto const& coll) {
        flags.set(TriggSelMB, coll.sel8() != 0);
        flags.set(TriggSelNOSAMEBUNCHPUP, coll.selection_bit(aod::evsel::kNoSameBunchPileup));
        flags.set(TriggSelNUMPVCONTRIBUTORS, coll.numContrib() > 1); /* TODO: make it configurable */
        flags.set(TriggSelVTXTOFMATCHED, coll.selection_bit(aod::evsel::kIsVertexTOFmatched));
        flags.set(TriggSelVTXTRDMATCHED, coll.selection_bit(aod::evsel::kIsVertexTRDmatched));
        flags.set(TriggSelNOCOLLINTRSTD, coll.selection_bit(aod::evsel::kNoCollInTimeRangeStandard));
        flags.set(TriggSelNOCOLLINROFSTD, coll.selection_bit(aod::evsel::kNoCollInRofStandard));
        flags.set(TriggSelISVERTEXITSTPC, coll.selection_bit(aod::evsel::kIsVertexITSTPC));
        flags.set(TriggSelISGOODZVTXFT0VSPV, coll.selection_bit(aod::evsel::kIsGoodZvtxFT0vsPV));
        flags.set(TriggSelGOODITSLAYER3, coll.selection_bit(aod::evsel::kIsGoodITSLayer3));
        flags.set(TriggSelGOODITSLAYER0123, coll.selection_bit(aod::evsel::kIsGoodITSLayer0123));
        flags.set(TriggSelGOODITSLAYERALL, coll.selection_bit(aod::evsel::kIsGoodITSLayersAll));
        flags.set(TriggSelNOGOODITSLAYER3, !coll.selection_bit(aod::evsel::kIsGoodITSLayer3));
        flags.set(TriggSelNOGOODITSLAYER0123, !coll.selection_bit(aod::evsel::kIsGoodITSLayer0123));
        flags.set(TriggSelNOGOODITSLAYERALL, !coll.selection_bit(aod::evsel::kIsGoodITSLayersAll));
      };
      setTriggerFlags(triggerFlags, collision);

      /* special treatment for no trigger selection */
      if (triggerSelectionFlags.test(TriggSelNONE)) {
        trigsel = true;
      } else {
        trigsel = ((triggerSelectionFlags & triggerFlags) == triggerSelectionFlags);
      }
    } break;
    default:
      break;
  }
  collisionFlags.set(CollSelTRIGGSELBIT, trigsel);
  return trigsel;
}

/// \brief Trigger selection by default: unknow subscribed collision table
template <typename CollisionObject>
inline bool triggerSelection(CollisionObject const&)
{
  LOGF(fatal, "Trigger selection not implemented for this kind of collisions");
  return true;
}

/// \brief Trigger selection for reconstructed collision tables without centrality/multiplicity
template <>
inline bool triggerSelection<aod::CollisionEvSel>(aod::CollisionEvSel const& collision)
{
  return triggerSelectionReco(collision);
}

/// \brief Trigger selection for reconstructed collision tables with Run 2 centrality/multiplicity
template <>
inline bool triggerSelection<aod::CollisionEvSelRun2Cent>(aod::CollisionEvSelRun2Cent const& collision)
{
  return triggerSelectionReco(collision);
}

/// \brief Trigger selection for reconstructed collision tables with centrality/multiplicity
template <>
inline bool triggerSelection<aod::CollisionEvSelCent>(aod::CollisionEvSelCent const& collision)
{
  return triggerSelectionReco(collision);
}

/// \brief Trigger selection for detector level collision tables without centrality/multiplicity
template <>
inline bool triggerSelection<soa::Join<aod::CollisionsEvSel, aod::McCollisionLabels>::iterator>(soa::Join<aod::CollisionsEvSel, aod::McCollisionLabels>::iterator const& collision)
{
  return triggerSelectionReco(collision);
}

/// \brief Trigger selection for detector level collision tables with Run 2 centrality/multiplicity
template <>
inline bool triggerSelection<soa::Join<aod::CollisionsEvSelRun2Cent, aod::McCollisionLabels>::iterator>(soa::Join<aod::CollisionsEvSelRun2Cent, aod::McCollisionLabels>::iterator const& collision)
{
  return triggerSelectionReco(collision);
}

/// \brief Trigger selection for detector level collision tables with centrality/multiplicity
template <>
inline bool triggerSelection<soa::Join<aod::CollisionsEvSelCent, aod::McCollisionLabels>::iterator>(soa::Join<aod::CollisionsEvSelCent, aod::McCollisionLabels>::iterator const& collision)
{
  return triggerSelectionReco(collision);
}

/// \brief Trigger selection for generator level collison table
template <>
inline bool triggerSelection<aod::McCollision>(aod::McCollision const&)
{
  return true;
}

//////////////////////////////////////////////////////////////////////////////////
/// Multiplicity extraction
//////////////////////////////////////////////////////////////////////////////////
static constexpr float ValidPercentileLowLimit = 0.0f;
static constexpr float ValidPercentileUpLimit = 100.0f;

/// \brief Extract the collision multiplicity from the event selection information
template <typename CollisionObject>
inline float extractMultiplicity(CollisionObject const& collision, CentMultEstimatorType est)
{
  switch (est) {
    case CentMultV0M:
      return collision.multFV0M();
      break;
    case CentMultCL0:
      return collision.multTracklets();
      break;
    case CentMultCL1:
      return collision.multTracklets();
      break;
    case CentMultFV0A:
      return collision.multFV0A();
      break;
    case CentMultFT0M:
      return collision.multFT0M();
      break;
    case CentMultFT0A:
      return collision.multFT0A();
      break;
    case CentMultFT0C:
      return collision.multFT0C();
      break;
    case CentMultNTPV:
      return collision.multNTracksPV();
      break;
    case CentMultNOCM:
      return collision.multFT0M();
      break;
    default:
      LOGF(fatal, "Centrality/Multiplicity estimator %d not supported yet", (int)est);
      return collision.multFT0M();
      break;
  }
}

//////////////////////////////////////////////////////////////////////////////////
/// Centrality selection
//////////////////////////////////////////////////////////////////////////////////

/// \brief The centrality/multiplicity percentile assigned to collisions when no estimator is used (CentMultNOCM)
inline constexpr float CentMultPercentileWithoutEstimator = 50.0f;

/// \brief Centrality/multiplicity percentile of a collision without centrality/multiplicity information:
/// only with no estimator (CentMultNOCM) the collision gets one
template <typename CollisionObject>
  requires(!o2::aod::HasRun2Centrality<CollisionObject> && !o2::aod::HasCentrality<CollisionObject>)
float getCentMultPercentile(const CollisionObject&, CentMultEstimatorType centMultEstimator)
{
  return (centMultEstimator == CentMultNOCM) ? CentMultPercentileWithoutEstimator : 105.0f;
}

/// \brief Centrality/multiplicity percentile of the collision with the given Run 1/2 estimator
template <typename CollisionObject>
  requires(o2::aod::HasRun2Centrality<CollisionObject>)
float getCentMultPercentile(const CollisionObject& collision, CentMultEstimatorType centMultEstimator)
{
  switch (centMultEstimator) {
    case CentMultV0M:
      return collision.centRun2V0M();
    case CentMultCL0:
      return collision.centRun2CL0();
    case CentMultCL1:
      return collision.centRun2CL1();
    default:
      return 105.0;
  }
}

/// \brief Centrality/multiplicity percentile of the collision with the given Run 3 estimator
template <typename CollisionObject>
  requires(o2::aod::HasCentrality<CollisionObject>)
float getCentMultPercentile(const CollisionObject& collision, CentMultEstimatorType centMultEstimator)
{
  switch (centMultEstimator) {
    case CentMultFV0A:
      return collision.centFV0A();
    case CentMultFT0M:
      return collision.centFT0M();
    case CentMultFT0A:
      return collision.centFT0A();
    case CentMultFT0C:
      return collision.centFT0C();
    case CentMultNTPV:
      return collision.centNTPV();
    default:
      return 105.0;
  }
}

/// \brief Whether a centrality/multiplicity percentile is a valid one
inline bool isCentMultPercentileValid(float centmult)
{
  return (ValidPercentileLowLimit < centmult) && (centmult < ValidPercentileUpLimit);
}

/// \brief Centrality selection when there is centrality/multiplicity information
template <typename CollisionObject>
inline bool centralitySelectionMult(const CollisionObject& collision, CentMultEstimatorType centMultEstimator, float& centmult)
{
  float mult = getCentMultPercentile(collision, centMultEstimator);
  if (isCentMultPercentileValid(mult)) {
    centmult = mult;
    collisionFlags.set(CollSelCENTRALITYBIT);
    return true;
  }
  return false;
}

/// \brief Centrality selection when there is not centrality/multiplicity information
template <typename CollisionObject>
inline bool centralitySelectionNoMult(CollisionObject const& collision, CentMultEstimatorType centMultEstimator, float& centmult)
{
  float mult = getCentMultPercentile(collision, centMultEstimator);
  if (isCentMultPercentileValid(mult)) {
    centmult = mult;
    collisionFlags.set(CollSelCENTRALITYBIT);
    return true;
  }
  return false;
}

/// \brief Centrality selection by default: unknown subscribed collision table
template <typename CollisionObject>
inline bool centralitySelection(CollisionObject const&, CentMultEstimatorType, float&)
{
  LOGF(fatal, "Centrality selection not implemented for this kind of collisions");
  return true;
}

/// \brief Centrality selection for reconstructed and detector level collision tables with centrality/multiplicity information
template <>
inline bool centralitySelection<aod::CollisionEvSelCent>(aod::CollisionEvSelCent const& collision, CentMultEstimatorType centMultEstimator, float& centmult)
{
  return centralitySelectionMult(collision, centMultEstimator, centmult);
}

/// \brief Centrality selection for reconstructed and detector level collision tables with Run 2 centrality/multiplicity information
template <>
inline bool centralitySelection<aod::CollisionEvSelRun2Cent>(aod::CollisionEvSelRun2Cent const& collision, CentMultEstimatorType centMultEstimator, float& centmult)
{
  return centralitySelectionMult(collision, centMultEstimator, centmult);
}

/// \brief Centrality selection for reconstructed and detector level collision tables without centrality/multiplicity information
template <>
inline bool centralitySelection<aod::CollisionEvSel>(aod::CollisionEvSel const& collision, CentMultEstimatorType centMultEstimator, float& centmult)
{
  return centralitySelectionNoMult(collision, centMultEstimator, centmult);
}

/// \brief Centrality selection for detector level collision tables without centrality/multiplicity
template <>
inline bool centralitySelection<soa::Join<aod::CollisionsEvSel, aod::McCollisionLabels>::iterator>(soa::Join<aod::CollisionsEvSel, aod::McCollisionLabels>::iterator const& collision, CentMultEstimatorType centMultEstimator, float& centmult)
{
  return centralitySelectionNoMult(collision, centMultEstimator, centmult);
}

/// \brief Centrality selection for detector level collision tables with centrality/multiplicity
template <>
inline bool centralitySelection<soa::Join<aod::CollisionsEvSelCent, aod::McCollisionLabels>::iterator>(soa::Join<aod::CollisionsEvSelCent, aod::McCollisionLabels>::iterator const& collision, CentMultEstimatorType centMultEstimator, float& centmult)
{
  return centralitySelectionMult(collision, centMultEstimator, centmult);
}

/// \brief Centrality selection for detector level collision tables with Run 2 centrality/multiplicity
template <>
inline bool centralitySelection<soa::Join<aod::CollisionsEvSelRun2Cent, aod::McCollisionLabels>::iterator>(soa::Join<aod::CollisionsEvSelRun2Cent, aod::McCollisionLabels>::iterator const& collision, CentMultEstimatorType centMultEstimator, float& centmult)
{
  return centralitySelectionMult(collision, centMultEstimator, centmult);
}

/// \brief Centrality selection for generator level collision table: the centrality/multiplicity comes already assigned
template <>
inline bool centralitySelection<aod::McCollision>(aod::McCollision const&, CentMultEstimatorType, float& centmult)
{
  return isCentMultPercentileValid(centmult);
}

/// @brief evalues the exclusion formula for the current multiplicity / centrality parameters
/// @return true if the collision is not excluded according to the formula false otherwise
/// WARNING: it has always to be called after filling the multiplicity / centrality observables
/// NOTE: for MC generator level does nothing, as expected
template <typename CollisionObject>
inline bool isCollisionNotExcluded()
{
  bool notExcluded = true;
  if constexpr (!framework::has_type_v<aod::mccollision::GeneratorsID, typename CollisionObject::all_columns>) {
    if (useCentralityMultiplicityCorrelationsExclusion) {
      [&]() {
        /* set the formula parameter values */
        for (size_t iPar = 0; iPar < observableIndexForCentralityMultiplicityParameter.size(); ++iPar) {
          multiplicityCentralityCorrelationsExclusion->SetParameter(iPar, collisionMultiplicityCentralityObservables[observableIndexForCentralityMultiplicityParameter[iPar]]);
        }
      }();
      notExcluded = multiplicityCentralityCorrelationsExclusion->Eval() != 0;
    }
  }
  collisionFlags.set(CollSelMULTCORRELATIONS, notExcluded);
  return notExcluded;
}

//////////////////////////////////////////////////////////////////////////////////
/// Occupancy selection
//////////////////////////////////////////////////////////////////////////////////

/// \brief select on the collision occupancy
/// \return true if collison passes the occupancy cut false otherwise
template <typename CollisionObject>
inline bool selectOnOccupancy(const CollisionObject& collision)
{
  switch (fOccupancyEstimation) {
    case OccupancyNOOCC:
      collisionFlags.set(CollSelOCCUPANCYBIT);
      return true;
    case OccupancyTRACKSOCC:
      if ((fMinOccupancy <= collision.trackOccupancyInTimeRange()) && (collision.trackOccupancyInTimeRange() < fMaxOccupancy)) {
        collisionFlags.set(CollSelOCCUPANCYBIT);
        return true;
      } else {
        return false;
      }
    case OccupancyFT0COCC:
      if ((fMinOccupancy <= collision.ft0cOccupancyInTimeRange()) && (collision.ft0cOccupancyInTimeRange() < fMaxOccupancy)) {
        collisionFlags.set(CollSelOCCUPANCYBIT);
        return true;
      } else {
        return false;
      }
    default:
      return false;
  }
}

/// \brief Occupancy selection by default: unknown subscribed collision table
template <typename CollisionObject>
inline bool occupancySelection(CollisionObject const&)
{
  LOGF(fatal, "Occupancy selection not implemented for this kind of collisions");
  return true;
}

/// \brief Occupancy selection for reconstructed and detector level collision tables with centrality/multiplicity information
template <>
inline bool occupancySelection<aod::CollisionEvSelCent>(aod::CollisionEvSelCent const& collision)
{
  return selectOnOccupancy(collision);
}

/// \brief Occupancy selection for reconstructed and detector level collision tables with Run 2 centrality/multiplicity information
template <>
inline bool occupancySelection<aod::CollisionEvSelRun2Cent>(aod::CollisionEvSelRun2Cent const&)
{
  return true;
}

/// \brief Occupancy selection for reconstructed and detector level collision tables without centrality/multiplicity information
template <>
inline bool occupancySelection<aod::CollisionEvSel>(aod::CollisionEvSel const& collision)
{
  return selectOnOccupancy(collision);
}

/// \brief Occupancy selection for detector level collision tables without centrality/multiplicity
template <>
inline bool occupancySelection<soa::Join<aod::CollisionsEvSel, aod::McCollisionLabels>::iterator>(soa::Join<aod::CollisionsEvSel, aod::McCollisionLabels>::iterator const& collision)
{
  return selectOnOccupancy(collision);
}

/// \brief Occupancy selection for detector level collision tables with centrality/multiplicity
template <>
inline bool occupancySelection<soa::Join<aod::CollisionsEvSelCent, aod::McCollisionLabels>::iterator>(soa::Join<aod::CollisionsEvSelCent, aod::McCollisionLabels>::iterator const& collision)
{
  return selectOnOccupancy(collision);
}

/// \brief Occupancy selection for detector level collision tables with Run 2 centrality/multiplicity
template <>
inline bool occupancySelection<soa::Join<aod::CollisionsEvSelRun2Cent, aod::McCollisionLabels>::iterator>(soa::Join<aod::CollisionsEvSelRun2Cent, aod::McCollisionLabels>::iterator const&)
{
  return true;
}

/// \brief Occupancy selection for generator level collision table
template <>
inline bool occupancySelection<aod::McCollision>(aod::McCollision const&)
{
  return true;
}

//////////////////////////////////////////////////////////////////////////////////
/// Z vertex selection
//////////////////////////////////////////////////////////////////////////////////

/// \brief The accepted z vertex range: min < zvtx < max
struct ZvtxRange {
  float min = 0.0f;
  float max = 0.0f;
};

/// \brief Whether a z vertex position is within the z vertex range
/// \param excludeZvtxZero if true, the z vertex position zero is excluded, as required when the tracks
/// are selected on only one side of the TPC central membrane
inline bool isZvtxInRange(float zvtx, ZvtxRange const& zvtxRange, bool excludeZvtxZero)
{
  return (zvtxRange.min < zvtx) && (zvtx < zvtxRange.max) && (!excludeZvtxZero || zvtx != 0.0f);
}

/// \brief Z vertex selection of the collision with the given z vertex range
template <typename CollisionObject>
inline bool zvtxSelection(CollisionObject const& collision, ZvtxRange const& zvtxRange, bool excludeZvtxZero)
{
  /* TODO: vertex quality checks */
  bool zvtxsel = isZvtxInRange(collision.posZ(), zvtxRange, excludeZvtxZero);
  collisionFlags.set(CollSelZVERTEXBIT, zvtxsel);
  return zvtxsel;
}

//////////////////////////////////////////////////////////////////////////////////
/// Event selection
//////////////////////////////////////////////////////////////////////////////////

/// \brief The event selection criteria shared by every variant: trigger, RCT, occupancy and multiplicities correlations
/// It starts the selection flags of the collision
template <typename CollisionObject>
inline bool isEventCommonSelected(CollisionObject const& collision)
{
  triggerFlags.reset();
  collisionFlags.reset();
  collisionFlags.set(CollSelIN);

  bool trigsel = triggerSelection(collision);

  /* run condition table information */
  bool rctsel = true;
  if (useRctInformation) {
    if constexpr (framework::has_type_v<aod::mccollision::GeneratorsID, typename CollisionObject::all_columns>) {
      /* RCT condition not considered for generator level */
    } else {
      if constexpr (framework::has_type_v<aod::evsel::Rct, typename CollisionObject::all_columns>) {
        if (!rctChecker.checkTable(collision)) {
          rctsel = false;
        }
      } else {
        LOGF(fatal, "RCT check required but the dataset does not have RCT information associated. Please, fix it");
      }
    }
  }
  collisionFlags.set(CollSelRCTBIT, rctsel);

  bool occupancysel = occupancySelection(collision);

  bool centmultexclusion = isCollisionNotExcluded<CollisionObject>();

  return trigsel && rctsel && occupancysel && centmultexclusion;
}

/// \brief The event selection of a collision which passed the common selection or not, as given by commonSelected,
/// with the given centrality/multiplicity estimator and z vertex range
/// It completes the selection flags of the collision started by isEventCommonSelected
template <typename CollisionObject>
inline bool isEventSelected(CollisionObject const& collision, bool commonSelected, CentMultEstimatorType centMultEstimator, ZvtxRange const& zvtxRange, bool excludeZvtxZero, float& centormult)
{
  bool zvtxsel = zvtxSelection(collision, zvtxRange, excludeZvtxZero);

  bool centmultsel = centralitySelection(collision, centMultEstimator, centormult);

  bool accepted = commonSelected && zvtxsel && centmultsel;

  if (accepted) {
    collisionFlags.set(CollSelSELECTED);
  }

  return accepted;
}

/// \brief The event selection of a collision with the given centrality/multiplicity estimator and z vertex range
template <typename CollisionObject>
inline bool isEventSelected(CollisionObject const& collision, CentMultEstimatorType centMultEstimator, ZvtxRange const& zvtxRange, bool excludeZvtxZero, float& centormult)
{
  bool commonSelected = isEventCommonSelected(collision);
  return isEventSelected(collision, commonSelected, centMultEstimator, zvtxRange, excludeZvtxZero, centormult);
}

//////////////////////////////////////////////////////////////////////////////////
/// Track selection
//////////////////////////////////////////////////////////////////////////////////

struct TpcExcludeTrack {
  TpcExcludeTrack() = default;
  explicit TpcExcludeTrack(TpcExclusionMethod m)
  {
    static constexpr float DefaultPhiBinShift = 0.5f;
    static constexpr int DefaultNoOfPhiBins = 72;
    switch (m) {
      case kNOEXCLUSION:
        method = m;
        break;
      case kSTATIC:
        if (phibinshift == DefaultPhiBinShift && phibins == DefaultNoOfPhiBins) {
          method = m;
        } else {
          LOGF(fatal, "Static TPC exclusion method with bin shift: %.2f and number of bins %d. Please fix it", phibinshift, phibins);
        }
        break;
      case kDYNAMIC:
        method = m;
        break;
      default:
        LOGF(fatal, "Wrong TPC tracks exclusion method %d. Please, fix it", static_cast<int>(m));
    }
    philow = 0.0f;
    phiup = constants::math::TwoPI;
    phibinwidth = (phiup - philow) / static_cast<float>(phibins);
    phiup = phiup - phibinwidth * phibinshift;
    philow = philow - phibinwidth * phibinshift;
  }

  template <typename TrackObject>
  int getPhiBinIx(TrackObject const& track)
  {
    float phi = RecoDecay::constrainAngle(track.phi(), philow);
    return static_cast<int>((phi - philow) / phibinwidth);
  }

  template <typename TrackObject>
  bool exclude(TrackObject const& track)
  {
    constexpr int NoOfTpcSectors = 18;
    constexpr float TpcPhiSectorWidth = (constants::math::TwoPI) / NoOfTpcSectors;

    switch (method) {
      case kNOEXCLUSION: {
        return false;
      }
      case kSTATIC: {
        int phiBinIx = getPhiBinIx(track);
        /* bins multiple of four have got sector border */
        if ((phiBinIx % 4) != 0) {
          return false;
        } else {
          return true;
        }
      }
      case kDYNAMIC: {
        float phiInTpcSector = std::fmod(track.phi(), TpcPhiSectorWidth);
        if (track.sign() > 0) {
          return (phiInTpcSector < positiveUpCut->Eval(track.pt())) && (positiveLowCut->Eval(track.pt()) < phiInTpcSector);
        } else {
          return (phiInTpcSector < negativeUpCut->Eval(track.pt())) && (negativeLowCut->Eval(track.pt()) < phiInTpcSector);
        }
      }
      default:
        return false;
    }
  }

  void setCuts(const std::string& pLowCut, const std::string& pUpCut, const std::string& nLowCut, const std::string& nUpCut)
  {
    LOGF(info, "Setting the TPC exclusion cuts: pLow=%s, pUp=%s, nLow=%s, nUp=%s", pLowCut, pUpCut, nLowCut, nUpCut);
    positiveLowCut = new TF1("posLowCut", pLowCut.c_str(), ptlow, ptup);
    positiveUpCut = new TF1("posUpCut", pUpCut.c_str(), ptlow, ptup);
    negativeLowCut = new TF1("negLowCut", nLowCut.c_str(), ptlow, ptup);
    negativeUpCut = new TF1("negUpCut", nUpCut.c_str(), ptlow, ptup);
  }

  TpcExclusionMethod method = kNOEXCLUSION;
  float phibinwidth = 0.0;
  TF1* positiveLowCut = nullptr;
  TF1* positiveUpCut = nullptr;
  TF1* negativeLowCut = nullptr;
  TF1* negativeUpCut = nullptr;
};

/// \brief Checks if the passed track is within the acceptance conditions of the analysis
/// \param track the track of interest
/// \return true if the track is in the acceptance, otherwise false
template <typename CollisionsObject, typename TrackObject>
inline bool inTheAcceptance(TrackObject const& track)
{
  /* the side on which the collision happened */
  float side = track.template collision_as<CollisionsObject>().posZ();

  /* overall minimum momentum cut for the analysis */
  if (!(overallminp < track.p())) {
    return false;
  }

  if constexpr (framework::has_type_v<aod::mctracklabel::McParticleId, typename TrackObject::all_columns>) {
    if (track.mcParticleId() < 0) {
      return false;
    }
  }

  /* check the side of the collision and decide if one side */
  if (onlyInOneSide) {
    if (side < 0) {
      if (track.eta() >= 0.0) {
        return false;
      }
    } else if (side > 0) {
      if (track.eta() <= 0.0) {
        return false;
      }
    } else {
      /* if only one side we should not have collisions with zvtx = 0 */
      LOGF(fatal, "Selecting one side tracks with a zvtx zero collision");
    }
  }

  if (ptlow < track.pt() && track.pt() < ptup && etalow < track.eta() && track.eta() < etaup) {
    return !tpcExcluder.exclude(track);
  }
  return false;
}

template <typename ParticleObject, typename MCCollisionObject>
void exploreMothers(ParticleObject& particle, MCCollisionObject& collision)
{
  for (const auto& m : particle.template mothers_as<aod::McParticles>()) {
    LOGF(info, "   mother index: %d", m.globalIndex());
    LOGF(info, "   Tracking back mother");
    LOGF(info, "   assigned collision Id: %d, looping on collision Id: %d", m.mcCollisionId(), collision.globalIndex());
    LOGF(info, "   index: %d, pdg code: %d", m.globalIndex(), m.pdgCode());
    LOGF(info, "   Passed  isPhysicalPrimary(): %s", m.isPhysicalPrimary() ? "YES" : "NO");

    exploreMothers(m, collision);
  }
}

inline float getCharge(float pdgCharge)
{
  static constexpr int NoOfBasicChargesPerUnitCharge = 3;
  float charge = (pdgCharge / NoOfBasicChargesPerUnitCharge >= 1) ? 1.0 : ((pdgCharge / NoOfBasicChargesPerUnitCharge <= -1) ? -1.0 : 0);
  return charge;
}

/// \brief Accepts or not the passed generated particle
/// \param track the particle of interest
/// \return `true` if the particle is accepted, `false` otherwise
template <typename ParticleObject, typename MCCollisionObject>
inline bool acceptParticle(ParticleObject& particle, MCCollisionObject const&)
{
  /* overall momentum cut */
  if (!(overallminp < particle.p())) {
    return false;
  }

  if (particle.isPhysicalPrimary()) {
    if ((particle.mcCollisionId() == 0) && traceCollId0) {
      LOGF(info, "Particle %d passed isPhysicalPrimary", particle.globalIndex());
    }

    if (ptlow < particle.pt() && particle.pt() < ptup && etalow < particle.eta() && particle.eta() < etaup) {
      return true;
    }
  } else {
    if ((particle.mcCollisionId() == 0) && traceCollId0) {
      LOGF(info, "Particle %d NOT passed isPhysicalPrimary", particle.globalIndex());
    }
  }
  return false;
}

//////////////////////////////////////////////////////////////////////////////////
/// PID
//////////////////////////////////////////////////////////////////////////////////

struct PIDSpeciesSelection {
  const std::vector<int> pdgcodes = {kElectron, kMuonMinus, kPiPlus, kKPlus, kProton, o2::constants::physics::kDeuteron};
  const std::vector<std::string_view> spnames = {"e", "mu", "pi", "ka", "p", "d"};
  const std::vector<std::string_view> sptitles = {"e", "#mu", "#pi", "K", "p", "d"};
  const std::vector<std::string_view> spfnames = {"E", "Mu", "Pi", "Ka", "Pr", "De"};
  const std::vector<std::string_view> spadjnames = {"Electron", "Muon", "Pion", "Kaon", "Proton", "Deuteron"};
  const std::vector<double> spmasses = {o2::constants::physics::MassElectron, o2::constants::physics::MassMuon, o2::constants::physics::MassPionCharged, o2::constants::physics::MassKaonCharged, o2::constants::physics::MassProton, o2::constants::physics::MassDeuteron};
  const std::vector<std::string_view> chadjnames = {"P", "M"};
  const char* hadname = "h";
  const char* hadtitle = "h";
  const char* hadfname = "Ha";
  uint getNSpecies() { return config.size(); }
  const char* getSpeciesName(uint8_t ix) { return spnames[species[ix]].data(); }
  const char* getSpeciesTitle(uint8_t ix) { return sptitles[species[ix]].data(); }
  const char* getSpeciesFName(uint8_t ix) { return spfnames[species[ix]].data(); }
  double getSpeciesMass(uint8_t ix) { return spmasses[species[ix]]; }
  const char* getHadName() { return hadname; }
  const char* getHadTitle() { return hadtitle; }
  const char* getHadFName() { return hadfname; }
  bool isSpeciesBeingSelected(uint8_t sp) { return std::find(species.begin(), species.end(), sp) != species.end(); }
  bool isGlobalSpecies(uint8_t isp, o2::track::PID::ID glsp) { return species[isp] == glsp; }
  void storePIDAdjustments(TList* lst)
  {
    auto storedetectorwithcharge = [&](auto& detectorstore, auto detectorname, auto charge) {
      for (uint isp = 0; isp < spadjnames.size(); ++isp) {
        TString fullhname = TString::Format("%s%s%s_Difference", detectorname, spadjnames[isp].data(), charge);
        detectorstore[isp] = dynamic_cast<TH1*>(lst->FindObject(fullhname.Data()));
      }
    };
    auto reportadjdetectorwithcharge = [&](auto& detectorstore, auto detectorname, auto charge) {
      for (uint isp = 0; isp < spadjnames.size(); ++isp) {
        if (detectorstore[isp] != nullptr) {
          LOGF(info, "Stored nsigmas adjust for detector %s and species %s%s in histogram %s", detectorname, spadjnames[isp].data(), charge, detectorstore[isp]->GetName());
        }
      }
    };
    storedetectorwithcharge(tpcnsigmasshiftpos, "TPC", "P");
    storedetectorwithcharge(tofnsigmasshiftpos, "TOF", "P");
    storedetectorwithcharge(tpcnsigmasshiftneg, "TPC", "M");
    storedetectorwithcharge(tofnsigmasshiftneg, "TOF", "M");

    reportadjdetectorwithcharge(tpcnsigmasshiftpos, "TPC", "P");
    reportadjdetectorwithcharge(tofnsigmasshiftpos, "TOF", "P");
    reportadjdetectorwithcharge(tpcnsigmasshiftneg, "TPC", "M");
    reportadjdetectorwithcharge(tofnsigmasshiftneg, "TOF", "M");
  }
  void addSpecies(uint8_t sp, o2::analysis::TrackSelectionPIDCfg* incfg)
  {
    o2::analysis::TrackSelectionPIDCfg* cfg = new o2::analysis::TrackSelectionPIDCfg(*incfg);
    config.push_back(cfg);
    species.push_back(sp);

    auto last = config[config.size() - 1];
    uint8_t lastsp = species[config.size() - 1];
    LOGF(info, "Inserted species %d with", lastsp);
    LOGF(info, "  minTPC nsigmas: el: %.2f, mu: %.2f, pi: %.2f, ka: %.2f, pr: %.2f, de: %.2f", last->mMinNSigmasTPC[0], last->mMinNSigmasTPC[1], last->mMinNSigmasTPC[2], last->mMinNSigmasTPC[3], last->mMinNSigmasTPC[4], last->mMinNSigmasTPC[5]);
    LOGF(info, "  maxTPC nsigmas: el: %.2f, mu: %.2f, pi: %.2f, ka: %.2f, pr: %.2f, de: %.2f", last->mMaxNSigmasTPC[0], last->mMaxNSigmasTPC[1], last->mMaxNSigmasTPC[2], last->mMaxNSigmasTPC[3], last->mMaxNSigmasTPC[4], last->mMaxNSigmasTPC[5]);
    LOGF(info, "  minTOF nsigmas: el: %.2f, mu: %.2f, pi: %.2f, ka: %.2f, pr: %.2f, de: %.2f", last->mMinNSigmasTOF[0], last->mMinNSigmasTOF[1], last->mMinNSigmasTOF[2], last->mMinNSigmasTOF[3], last->mMinNSigmasTOF[4], last->mMinNSigmasTOF[5]);
    LOGF(info, "  maxTOF nsigmas: el: %.2f, mu: %.2f, pi: %.2f, ka: %.2f, pr: %.2f, de: %.2f", last->mMaxNSigmasTOF[0], last->mMaxNSigmasTOF[1], last->mMaxNSigmasTOF[2], last->mMaxNSigmasTOF[3], last->mMaxNSigmasTOF[4], last->mMaxNSigmasTOF[5]);
    LOGF(info, "  %.1f < pT < %.1f", last->mPtMin, last->mPtMax);
  }
  void addExcludedSpecies(uint8_t sp, const o2::analysis::TrackSelectionPIDCfg* incfg)
  {
    o2::analysis::TrackSelectionPIDCfg* cfg = new o2::analysis::TrackSelectionPIDCfg(*incfg);
    configexclude.push_back(cfg);
    speciesexclude.push_back(sp);
    auto last = configexclude[configexclude.size() - 1];
    uint8_t lastsp = speciesexclude[configexclude.size() - 1];

    LOGF(info, "Inserted species %d for exclusion with", lastsp);
    LOGF(info, "  minTPC nsigmas: el: %.2f, mu: %.2f, pi: %.2f, ka: %.2f, pr: %.2f, de: %.2f", last->mMinNSigmasTPC[0], last->mMinNSigmasTPC[1], last->mMinNSigmasTPC[2], last->mMinNSigmasTPC[3], last->mMinNSigmasTPC[4], last->mMinNSigmasTPC[5]);
    LOGF(info, "  maxTPC nsigmas: el: %.2f, mu: %.2f, pi: %.2f, ka: %.2f, pr: %.2f, de: %.2f", last->mMaxNSigmasTPC[0], last->mMaxNSigmasTPC[1], last->mMaxNSigmasTPC[2], last->mMaxNSigmasTPC[3], last->mMaxNSigmasTPC[4], last->mMaxNSigmasTPC[5]);
    LOGF(info, "  minTOF nsigmas: el: %.2f, mu: %.2f, pi: %.2f, ka: %.2f, pr: %.2f, de: %.2f", last->mMinNSigmasTOF[0], last->mMinNSigmasTOF[1], last->mMinNSigmasTOF[2], last->mMinNSigmasTOF[3], last->mMinNSigmasTOF[4], last->mMinNSigmasTOF[5]);
    LOGF(info, "  maxTOF nsigmas: el: %.2f, mu: %.2f, pi: %.2f, ka: %.2f, pr: %.2f, de: %.2f", last->mMaxNSigmasTOF[0], last->mMaxNSigmasTOF[1], last->mMaxNSigmasTOF[2], last->mMaxNSigmasTOF[3], last->mMaxNSigmasTOF[4], last->mMaxNSigmasTOF[5]);
    LOGF(info, "  %.1f < pT < %.1f", last->mPtMin, last->mPtMax);
  }
  template <StrongDebugging outdebug, typename TrackObject>
  int8_t whichSpecies(TrackObject const& track)
  {
    TString debuginfo;
    std::vector<float> tpcnsigmas = {track.tpcNSigmaEl(), track.tpcNSigmaMu(), track.tpcNSigmaPi(), track.tpcNSigmaKa(), track.tpcNSigmaPr(), track.tpcNSigmaDe()};
    std::vector<float> tofnsigmas = {track.tofNSigmaEl(), track.tofNSigmaMu(), track.tofNSigmaPi(), track.tofNSigmaKa(), track.tofNSigmaPr(), track.tofNSigmaDe()};

    auto outmomentumdebug = [&]() {
      if constexpr (outdebug != 0) {
        debuginfo += TString::Format("%.5f,%.5f,%.5f,%d,%.2f,%.4f,", track.p(), track.tpcInnerParam(), track.pt(), track.hasTOF() ? 1 : 0, track.tpcSignal(), track.beta());
      }
    };
    auto outnsigmasdebug = [&]() {
      if constexpr (outdebug != 0) {
        for (auto const& tpcn : tpcnsigmas) {
          debuginfo += TString::Format("%.4f,", tpcn);
        }
        for (auto const& tofn : tofnsigmas) {
          debuginfo += TString::Format("%.4f,", tofn);
        }
      }
    };

    /* out debug if needed */
    outmomentumdebug();
    /* out debug if needed */
    outnsigmasdebug();

    auto closeTo = [](const auto& values, const auto& mindet, const auto& maxdet, uint8_t sp) {
      if (mindet[sp] <= values[sp] && values[sp] < maxdet[sp]) {
        return true;
      } else {
        return false;
      }
    };
    auto awayFrom = [&](const auto& values, const auto& mindet, const auto& maxdet, uint8_t sp) {
      for (size_t ix = 0; ix < pdgcodes.size(); ix++) {
        if (ix != sp) {
          if (mindet[ix] <= values[ix] && values[ix] < maxdet[ix]) {
            return false;
          }
        } else {
          continue;
        }
      }
      return true;
    };
    auto closeToTPC = [&](auto& config, uint8_t sp) {
      return closeTo(tpcnsigmas, config->mMinNSigmasTPC, config->mMaxNSigmasTPC, sp);
    };
    auto awayFromTPC = [&](auto& config, uint8_t sp) {
      return awayFrom(tpcnsigmas, config->mMinNSigmasTPC, config->mMaxNSigmasTPC, sp);
    };
    auto closeToTOF = [&](auto& config, uint8_t sp) {
      return closeTo(tofnsigmas, config->mMinNSigmasTOF, config->mMaxNSigmasTOF, sp);
    };
    auto closeToTPCTOF = [&](auto& config, uint8_t sp) {
      if (config->m2Dcut) {
        float a = (config->mMaxNSigmasTPC[sp] - config->mMinNSigmasTPC[sp]) / 2.0;
        float b = (config->mMaxNSigmasTOF[sp] - config->mMinNSigmasTOF[sp]) / 2.0;
        float oa = (config->mMaxNSigmasTPC[sp] + config->mMinNSigmasTPC[sp]) / 2.0;
        float ob = (config->mMaxNSigmasTOF[sp] + config->mMinNSigmasTOF[sp]) / 2.0;
        float vtpc = tpcnsigmas[sp] - oa;
        float vtof = tofnsigmas[sp] - ob;
        return ((vtpc * vtpc / a / a + vtof * vtof / b / b) < 1);
      } else {
        return closeToTPC(config, sp) && closeToTOF(config, sp);
      }
    };
    auto awayFromTPCTOF = [&](auto& config, uint8_t sp) {
      for (uint8_t ix = 0; ix < pdgcodes.size(); ++ix) {
        if (ix != sp) {
          if (closeToTPCTOF(config, ix)) {
            return false;
          }
        } else {
          continue;
        }
      }
      return true;
    };
    auto aboveThreshold = [&](const auto& config) {
      return ((config->mPThreshold > 0.0) && (config->mPThreshold < track.p()));
    };
    auto isA = [&](auto& config, uint8_t sp) {
      if (track.hasTOF()) {
        return closeToTPCTOF(config, sp) && awayFromTPCTOF(config, sp);
      } else {
        if (aboveThreshold(config)) {
          if (config->mRequireTOF) {
            return false;
          }
        }
      }
      /* we are here                                                */
      /* - below the threshold                                      */
      /* - above the threshold without TOF and without requiring it */
      /* so we check only the TPC information                       */
      return closeToTPC(config, sp) && awayFromTPC(config, sp);
    };

    auto adjustnsigmas = [&]() {
      if (track.sign() > 0) {
        for (uint isp = 0; isp < spnames.size(); ++isp) {
          if (tpcnsigmasshiftpos[isp] != nullptr) {
            TH1* h = tpcnsigmasshiftpos[isp];
            tpcnsigmas[isp] -= h->GetBinContent(h->GetXaxis()->FindFixBin(track.p()));
          }
          if (tofnsigmasshiftpos[isp] != nullptr) {
            TH1* h = tofnsigmasshiftpos[isp];
            tofnsigmas[isp] -= h->GetBinContent(h->GetXaxis()->FindFixBin(track.p()));
          }
        }
      } else {
        for (uint isp = 0; isp < spnames.size(); ++isp) {
          if (tpcnsigmasshiftneg[isp] != nullptr) {
            TH1* h = tpcnsigmasshiftneg[isp];
            tpcnsigmas[isp] -= h->GetBinContent(h->GetXaxis()->FindFixBin(track.p()));
          }
          if (tofnsigmasshiftneg[isp] != nullptr) {
            TH1* h = tofnsigmasshiftneg[isp];
            tofnsigmas[isp] -= h->GetBinContent(h->GetXaxis()->FindFixBin(track.p()));
          }
        }
      }
    };

    auto outpiddebug = [&](int code, int pid, int pid2) {
      if constexpr (outdebug != 0) {
        int truepid = -1;
        int isphysicalprimary = -1;
        int process = -1;
        if constexpr (framework::has_type_v<aod::mctracklabel::McParticleId, typename TrackObject::all_columns>) {
          if (!(track.mcParticleId() < 0)) {
            auto particle = track.template mcParticle_as<aod::McParticles>();
            truepid = particle.pdgCode();
            isphysicalprimary = particle.isPhysicalPrimary() ? 1 : 0;
            process = particle.getProcess();
          }
        }
        debuginfo += TString::Format("%d,%d,%d,%d,%d,%d\n", code, pid, pid2, truepid, isphysicalprimary, process);
        debugstream << debuginfo;
      }
    };

    /* adjust the nsigmas values if appropriate */
    adjustnsigmas();
    /* out debug info if needed */
    outnsigmasdebug();

    /* let's first check the exclusion from the analysis */
    for (uint8_t ix = 0; ix < configexclude.size(); ++ix) {
      if (isA(configexclude[ix], speciesexclude[ix])) {
        /* out debug info if needed */
        outpiddebug(1, speciesexclude[ix], -1);
        return -(ix + 1);
      }
    }
    /* we don't exclude it so check which species if any required */
    if (config.size() > 0) {
      int8_t id = -127;
      for (uint8_t ix = 0; ix < config.size(); ++ix) {
        if (isA(config[ix], species[ix])) {
          if (id < 0) {
            id = ix;
          } else {
            /* out debug info if needed */
            outpiddebug(2, species[id], species[ix]);
            /* already identified once */
            return -127;
          }
        }
      }
      /* check a species transverse momentum cut */
      if (!(id < 0)) {
        /* identified */
        if ((track.pt() < config[id]->mPtMin) || config[id]->mPtMax < track.pt()) {
          /* rejected */
          outpiddebug(4, species[id], -1);
          return -127;
        }
      }
      /* out debug info if needed */
      if (id < 0) {
        /* not identified */
        outpiddebug(3, -1, -1);
      } else {
        /* identified */
        outpiddebug(0, species[id], -1);
      }
      return id;
    } else {
      outpiddebug(0, 0, -1);
      /* charged hadron */
      return 0;
    }
  }
  template <typename ParticleObject>
  int8_t whichTruthSpecies(ParticleObject part)
  {
    int pdgcode = std::abs(part.pdgCode());
    /* let's first check the exclusion from the analysis */
    for (uint8_t ix = 0; ix < configexclude.size(); ++ix) {
      if (pdgcode == pdgcodes[speciesexclude[ix]]) {
        return -(ix + 1);
      }
    }
    /* we don't exclude it so check which species if any required */
    if (config.size() > 0) {
      for (uint8_t ix = 0; ix < config.size(); ++ix) {
        if (pdgcode == pdgcodes[species[ix]]) {
          /* check a species transverse momentum cut */
          if ((part.pt() < config[ix]->mPtMin) || config[ix]->mPtMax < part.pt()) {
            /* rejected */
            return -127;
          }
          return ix;
        }
      }
      return -127;
    } else {
      return 0;
    }
  }

  template <typename ParticleObject>
  int8_t whichTruthPrimarySpecies(ParticleObject part)
  {
    if (part.isPhysicalPrimary()) {
      return whichTruthSpecies(part);
    } else {
      return -127;
    }
  }

  template <typename ParticleObject>
  int8_t whichTruthSecondarySpecies(ParticleObject part)
  {
    if (!(part.isPhysicalPrimary())) {
      return whichTruthSpecies(part);
    } else {
      return -127;
    }
  }

  template <typename ParticleObject>
  int8_t whichTruthSecFromDecaySpecies(ParticleObject part)
  {
    if (!(part.isPhysicalPrimary()) && (part.getProcess() == TMCProcess::kPDecay)) {
      return whichTruthSpecies(part);
    } else {
      return -127;
    }
  }

  template <typename ParticleObject>
  int8_t whichTruthSecFromMaterialSpecies(ParticleObject part)
  {
    if (!(part.isPhysicalPrimary()) && (part.getProcess() != TMCProcess::kPDecay)) {
      return whichTruthSpecies(part);
    } else {
      return -127;
    }
  }

  std::vector<const o2::analysis::TrackSelectionPIDCfg*> config;        ///< the PID selection configuration of the species to include in the analysis
  std::vector<uint8_t> species;                                         ///< the species index of the species to include in the analysis
  std::vector<const o2::analysis::TrackSelectionPIDCfg*> configexclude; ///< the PID selection configuration of the species to exclude from the analysis
  std::vector<uint8_t> speciesexclude;                                  ///< the species index of teh species to exclude from the analysis
  std::vector<TH1*> tpcnsigmasshiftpos{spnames.size(), nullptr};
  std::vector<TH1*> tpcnsigmasshiftneg{spnames.size(), nullptr};
  std::vector<TH1*> tofnsigmasshiftpos{spnames.size(), nullptr};
  std::vector<TH1*> tofnsigmasshiftneg{spnames.size(), nullptr};
};

//////////////////////////////////////////////////////////////////////////////////
/// Track selection configuration, with the options with systematic variants
//////////////////////////////////////////////////////////////////////////////////

/* The tuning of the track type selection: each option is configured as "default;variant1;...". An empty
   value is not set: the value of the track type applies. The DCAxy and DCAz limits are tied: they have
   the same number of values and the k-th DCA variant takes the k-th value of both. */
inline constexpr char TrackSelectionTuneNotSet[] = "";
inline constexpr char TuneItsClustersName[] = "cfgTuneTrackSelection.itsClusters";
inline constexpr char TuneTpcClustersName[] = "cfgTuneTrackSelection.tpcClusters";
inline constexpr char TuneTpcCrossedRowsName[] = "cfgTuneTrackSelection.tpcCrossedRows";
inline constexpr char TuneTpcCrossedRowsOverFindableClustersName[] = "cfgTuneTrackSelection.tpcCrossedRowsOverFindableClusters";
inline constexpr char TuneTpcSharedClustersFractionName[] = "cfgTuneTrackSelection.tpcSharedClustersFraction";
inline constexpr char TuneDcaXYName[] = "cfgTuneTrackSelection.dcaXY";
inline constexpr char TuneDcaZName[] = "cfgTuneTrackSelection.dcaZ";
inline constexpr char TuneDcaLockstep[] = "cfgTuneTrackSelection.dca";

/// \brief The tuning of the track type selection, with its systematic variants. Owned by dpt-dpt-filter-tracks
struct DptDptTrackSelectionTune : o2::framework::ConfigurableGroup {
  std::string prefix = "cfgTuneTrackSelection";
  /// minimum number of ITS clusters, requiring a hit in any of the three inner layers
  o2::analysis::cutvariants::Cut<std::optional<int>, o2::analysis::cutvariants::CutKind::TrackQuality, TuneItsClustersName, TrackSelectionTuneNotSet> itsClusters;
  /// minimum number of TPC clusters
  o2::analysis::cutvariants::Cut<std::optional<int>, o2::analysis::cutvariants::CutKind::TrackQuality, TuneTpcClustersName, TrackSelectionTuneNotSet> tpcClusters;
  /// minimum number of TPC crossed rows
  o2::analysis::cutvariants::Cut<std::optional<int>, o2::analysis::cutvariants::CutKind::TrackQuality, TuneTpcCrossedRowsName, TrackSelectionTuneNotSet> tpcCrossedRows;
  /// minimum ratio of TPC crossed rows over findable clusters
  o2::analysis::cutvariants::Cut<std::optional<float>, o2::analysis::cutvariants::CutKind::TrackQuality, TuneTpcCrossedRowsOverFindableClustersName, TrackSelectionTuneNotSet> tpcCrossedRowsOverFindableClusters;
  /// maximum fraction of TPC shared clusters
  o2::analysis::cutvariants::Cut<std::optional<float>, o2::analysis::cutvariants::CutKind::TrackQuality, TuneTpcSharedClustersFractionName, TrackSelectionTuneNotSet> tpcSharedClustersFraction;
  /// maximum DCA in the transverse plane, in cm, tied to dcaZ
  o2::analysis::cutvariants::Cut<std::optional<float>, o2::analysis::cutvariants::CutKind::TrackQuality, TuneDcaXYName, TrackSelectionTuneNotSet, 0, TuneDcaLockstep> dcaXY;
  /// maximum DCA along the beam axis, in cm, tied to dcaXY
  o2::analysis::cutvariants::Cut<std::optional<float>, o2::analysis::cutvariants::CutKind::TrackQuality, TuneDcaZName, TrackSelectionTuneNotSet, 0, TuneDcaLockstep> dcaZ;
};

/* The ambiguous tracks option: each value is "reject" (the tracks compatible with more than one
   collision, or with another one, are rejected) or "allow" */
inline constexpr char AmbiguousTracksOptionName[] = "cfgAmbiguousTracks";
inline constexpr char AmbiguousTracksOptionDefault[] = "reject";
inline constexpr char AmbiguousTracksReject[] = "reject";
inline constexpr char AmbiguousTracksAllow[] = "allow";

/// \brief The ambiguous tracks option, with its systematic variants. Owned by dpt-dpt-filter-tracks
using AmbiguousTracksOption = o2::analysis::cutvariants::Cut<std::string, o2::analysis::cutvariants::CutKind::TrackQuality, AmbiguousTracksOptionName, AmbiguousTracksOptionDefault>;

//////////////////////////////////////////////////////////////////////////////////
/// PID configuration, with its systematic variants
//////////////////////////////////////////////////////////////////////////////////

/* The PID selection of each species: single values (fixed) and a table of nsigmas windows with
   variants. The rows are the TPC and TOF lower and upper limits, the columns the six hypotheses; each
   cell is "default;variant1;...". The entry of the species itself is its accept window, the others
   are its reject bands. The PID variants are tied: every species in use has the same number of values,
   and the k-th PID variant takes the k-th value of all of them, each with its own values. */
inline constexpr char PidFalse[] = "false";
inline constexpr char PidTrue[] = "true";
inline constexpr char PidPThresholdDefault[] = "0";
inline constexpr char PidPtMinDefault[] = "0.2";
inline constexpr char PidPtMaxDefault[] = "2";
inline const std::vector<std::string> PidNSigmasRowLabels = {"tpcMin", "tpcMax", "tofMin", "tofMax"};
inline const std::vector<std::string> PidHypothesesColumnLabels = {"e", "mu", "pi", "ka", "p", "d"};
inline const std::string PidNSigmasDefault[4][6] = {{"0", "0", "-3", "-3", "-3", "-3"},
                                                    {"0", "0", "3", "3", "3", "3"},
                                                    {"0", "0", "-3", "-3", "-3", "-3"},
                                                    {"0", "0", "3", "3", "3", "3"}};

struct ElectronPIDSelectionNames {
  static constexpr char UseIt[] = "cfgElectronPIDSelection.useIt";
  static constexpr char Exclude[] = "cfgElectronPIDSelection.exclude";
  static constexpr char PThreshold[] = "cfgElectronPIDSelection.pThreshold";
  static constexpr char RequireTOF[] = "cfgElectronPIDSelection.requireTOF";
  static constexpr char TwoDCut[] = "cfgElectronPIDSelection.twoDCut";
  static constexpr char PtMin[] = "cfgElectronPIDSelection.ptMin";
  static constexpr char PtMax[] = "cfgElectronPIDSelection.ptMax";
  static constexpr char NSigmas[] = "cfgElectronPIDSelection.nSigmas";
};
struct MuonPIDSelectionNames {
  static constexpr char UseIt[] = "cfgMuonPIDSelection.useIt";
  static constexpr char Exclude[] = "cfgMuonPIDSelection.exclude";
  static constexpr char PThreshold[] = "cfgMuonPIDSelection.pThreshold";
  static constexpr char RequireTOF[] = "cfgMuonPIDSelection.requireTOF";
  static constexpr char TwoDCut[] = "cfgMuonPIDSelection.twoDCut";
  static constexpr char PtMin[] = "cfgMuonPIDSelection.ptMin";
  static constexpr char PtMax[] = "cfgMuonPIDSelection.ptMax";
  static constexpr char NSigmas[] = "cfgMuonPIDSelection.nSigmas";
};
struct PionPIDSelectionNames {
  static constexpr char UseIt[] = "cfgPionPIDSelection.useIt";
  static constexpr char Exclude[] = "cfgPionPIDSelection.exclude";
  static constexpr char PThreshold[] = "cfgPionPIDSelection.pThreshold";
  static constexpr char RequireTOF[] = "cfgPionPIDSelection.requireTOF";
  static constexpr char TwoDCut[] = "cfgPionPIDSelection.twoDCut";
  static constexpr char PtMin[] = "cfgPionPIDSelection.ptMin";
  static constexpr char PtMax[] = "cfgPionPIDSelection.ptMax";
  static constexpr char NSigmas[] = "cfgPionPIDSelection.nSigmas";
};
struct KaonPIDSelectionNames {
  static constexpr char UseIt[] = "cfgKaonPIDSelection.useIt";
  static constexpr char Exclude[] = "cfgKaonPIDSelection.exclude";
  static constexpr char PThreshold[] = "cfgKaonPIDSelection.pThreshold";
  static constexpr char RequireTOF[] = "cfgKaonPIDSelection.requireTOF";
  static constexpr char TwoDCut[] = "cfgKaonPIDSelection.twoDCut";
  static constexpr char PtMin[] = "cfgKaonPIDSelection.ptMin";
  static constexpr char PtMax[] = "cfgKaonPIDSelection.ptMax";
  static constexpr char NSigmas[] = "cfgKaonPIDSelection.nSigmas";
};
struct ProtonPIDSelectionNames {
  static constexpr char UseIt[] = "cfgProtonPIDSelection.useIt";
  static constexpr char Exclude[] = "cfgProtonPIDSelection.exclude";
  static constexpr char PThreshold[] = "cfgProtonPIDSelection.pThreshold";
  static constexpr char RequireTOF[] = "cfgProtonPIDSelection.requireTOF";
  static constexpr char TwoDCut[] = "cfgProtonPIDSelection.twoDCut";
  static constexpr char PtMin[] = "cfgProtonPIDSelection.ptMin";
  static constexpr char PtMax[] = "cfgProtonPIDSelection.ptMax";
  static constexpr char NSigmas[] = "cfgProtonPIDSelection.nSigmas";
};
struct DeuteronPIDSelectionNames {
  static constexpr char UseIt[] = "cfgDeuteronPIDSelection.useIt";
  static constexpr char Exclude[] = "cfgDeuteronPIDSelection.exclude";
  static constexpr char PThreshold[] = "cfgDeuteronPIDSelection.pThreshold";
  static constexpr char RequireTOF[] = "cfgDeuteronPIDSelection.requireTOF";
  static constexpr char TwoDCut[] = "cfgDeuteronPIDSelection.twoDCut";
  static constexpr char PtMin[] = "cfgDeuteronPIDSelection.ptMin";
  static constexpr char PtMax[] = "cfgDeuteronPIDSelection.ptMax";
  static constexpr char NSigmas[] = "cfgDeuteronPIDSelection.nSigmas";
};

/// \brief The PID selection of one species, with its systematic variants
template <typename Names>
struct DptDptPIDSpeciesSelection : o2::framework::ConfigurableGroup {
  static constexpr bool IsPidSpecies = true;

  o2::analysis::cutvariants::Cut<bool, o2::analysis::cutvariants::CutKind::Fixed, Names::UseIt, PidFalse> useIt;                                                           ///< include the species in the PID selection
  o2::analysis::cutvariants::Cut<bool, o2::analysis::cutvariants::CutKind::Fixed, Names::Exclude, PidFalse> exclude;                                                       ///< the identified tracks are excluded from the analysis
  o2::analysis::cutvariants::Cut<float, o2::analysis::cutvariants::CutKind::Fixed, Names::PThreshold, PidPThresholdDefault> pThreshold;                                    ///< momentum threshold for considering the TOF information
  o2::analysis::cutvariants::Cut<bool, o2::analysis::cutvariants::CutKind::Fixed, Names::RequireTOF, PidTrue> requireTOF;                                                  ///< require the TOF information above the momentum threshold
  o2::analysis::cutvariants::Cut<bool, o2::analysis::cutvariants::CutKind::Fixed, Names::TwoDCut, PidTrue> twoDCut;                                                        ///< elliptic cut on the TPC and TOF nsigmas
  o2::analysis::cutvariants::Cut<float, o2::analysis::cutvariants::CutKind::Fixed, Names::PtMin, PidPtMinDefault> ptMin;                                                   ///< lower pT limit for the species
  o2::analysis::cutvariants::Cut<float, o2::analysis::cutvariants::CutKind::Fixed, Names::PtMax, PidPtMaxDefault> ptMax;                                                   ///< upper pT limit for the species
  o2::analysis::cutvariants::TableCut<o2::analysis::cutvariants::CutKind::Pid, Names::NSigmas, PidNSigmasDefault, PidNSigmasRowLabels, PidHypothesesColumnLabels> nSigmas; ///< the nsigmas windows

  /// \brief Whether the species is in use, included or excluded: only meaningful once set up
  bool inUse() const { return useIt[0]; }

  /// \brief The PID configuration of the species with the given PID value; the default one for a species not in use
  TrackSelectionPIDCfg getConfiguration(int pidValue) const
  {
    auto const& windows = nSigmas[inUse() ? static_cast<std::size_t>(pidValue) : 0];
    TrackSelectionPIDCfg configuration;
    configuration.mUseIt = useIt[0];
    configuration.mExclude = exclude[0];
    configuration.mPThreshold = pThreshold[0];
    configuration.mRequireTOF = requireTOF[0];
    configuration.m2Dcut = twoDCut[0];
    configuration.mPtMin = ptMin[0];
    configuration.mPtMax = ptMax[0];
    configuration.mMinNSigmasTPC = windows[0];
    configuration.mMaxNSigmasTPC = windows[1];
    configuration.mMinNSigmasTOF = windows[2];
    configuration.mMaxNSigmasTOF = windows[3];
    return configuration;
  }
};

/// \brief The PID selection of all the species, in species index order. Owned by dpt-dpt-filter-tracks
struct DptDptPIDSelection : o2::framework::ConfigurableGroup {
  DptDptPIDSpeciesSelection<ElectronPIDSelectionNames> electron;
  DptDptPIDSpeciesSelection<MuonPIDSelectionNames> muon;
  DptDptPIDSpeciesSelection<PionPIDSelectionNames> pion;
  DptDptPIDSpeciesSelection<KaonPIDSelectionNames> kaon;
  DptDptPIDSpeciesSelection<ProtonPIDSelectionNames> proton;
  DptDptPIDSpeciesSelection<DeuteronPIDSelectionNames> deuteron;
};

/// \brief Adds to `selection` the species analysed by dpt-dpt-filter-tracks, in use and not excluded,
/// read from its options. For the tasks which only need the analysed species
inline void addFilterTracksAnalysedSpecies(o2::framework::InitContext& initContext, PIDSpeciesSelection& selection)
{
  using o2::analysis::cutvariants::parseValue;
  DptDptPIDSelection pidSelection; /* not registered as configurables: only its option names are used */
  o2::analysis::cutvariants::forEachSpecies(pidSelection, [&initContext, &selection](auto& species, int sp) {
    std::string useIt = PidFalse;
    std::string exclude = PidFalse;
    if (o2::common::core::getTaskOptionValue(initContext, "dpt-dpt-filter-tracks", species.useIt.optionName(), useIt, false) &&
        o2::common::core::getTaskOptionValue(initContext, "dpt-dpt-filter-tracks", species.exclude.optionName(), exclude, false)) {
      if (parseValue<bool>(species.useIt.optionName(), useIt) && !parseValue<bool>(species.exclude.optionName(), exclude)) {
        TrackSelectionPIDCfg configuration;
        configuration.mUseIt = true;
        selection.addSpecies(sp, &configuration);
      }
    }
  });
}

//////////////////////////////////////////////////////////////////////////////////
/// Event selection configuration, with the cuts with systematic variants
//////////////////////////////////////////////////////////////////////////////////

/// \brief Number of system types and of multiplicity sources, rows and columns of the event selection tables
inline constexpr int NoOfSystemTypes = 11;
inline constexpr int NoOfMultiplicitySources = 8;

/// \brief Default upper limits of the multiplicity observables, per system type and multiplicity source
inline constexpr float MultiplicityUpperLimitBase[NoOfSystemTypes][NoOfMultiplicitySources] = {
  /* T0A, T0C, T0M, V0A, V0C, V0M, tracks, PV contr. tracks */
  {30e3f, 10e3f, 40e3f, 50e3f, 70e3f, 100e3f, 10e3f, 400.0f}, /* no system */
  {30e3f, 10e3f, 40e3f, 50e3f, 70e3f, 50e3f, 5e3f, 400.0f},   /* pp Run2 */
  {30e3f, 10e3f, 40e3f, 50e3f, 70e3f, 100e3f, 10e3f, 400.0f}, /* pPb Run2 */
  {30e3f, 10e3f, 40e3f, 50e3f, 70e3f, 100e3f, 10e3f, 400.0f}, /* Pbp Run2 */
  {30e3f, 10e3f, 40e3f, 50e3f, 70e3f, 100e3f, 10e3f, 400.0f}, /* PbPb Run2 */
  {30e3f, 10e3f, 40e3f, 50e3f, 70e3f, 100e3f, 10e3f, 400.0f}, /* XeXe Run2 */
  {30e3f, 10e3f, 40e3f, 50e3f, 70e3f, 50e3f, 5e3f, 400.0f},   /* pp Run3 */
  {30e3f, 10e3f, 40e3f, 50e3f, 70e3f, 100e3f, 10e3f, 400.0f}, /* PbPb Run3 */
  {30e3f, 10e3f, 40e3f, 50e3f, 70e3f, 50e3f, 5e3f, 400.0f},   /* NeNe Run3 */
  {30e3f, 10e3f, 40e3f, 50e3f, 70e3f, 50e3f, 5e3f, 400.0f},   /* OO Run3 */
  {30e3f, 10e3f, 40e3f, 50e3f, 70e3f, 50e3f, 5e3f, 400.0f}    /* pO Run3 */
};

/// \brief Default multiplicity/centrality correlations exclusion formulae, per system type
inline const std::string multiplicityCentralityCorrelationsFormulaBase[NoOfSystemTypes][1] = { // NOLINT
  /* no system */ {""},
  /* pp Run2   */ {""},
  /* pPb Run2  */ {""},
  /* Pbp Run2  */ {""},
  /* PbPb Run2 */ {""},
  /* XeXe Run2 */ {""},
  /* pp Run3   */ {""},
  /* PbPb Run3 */ {""},
  /* NeNe Run3 */ {"((221.987-0.706581*[CT0C]+0.00906828*[CT0C]*[CT0C]-23.5275*sqrt([CT0C])-2.5*(38.5823+2.00054*[CT0C]+0.0125088*[CT0C]*[CT0C]-8.47825*sqrt([CT0C])-0.273493*[CT0C]*sqrt([CT0C])))<=[MNGLTRK])&&((-0.0729502+0.79403*[MNPVC]+5.0*(0.032005+0.00372503*[MNPVC]-7.18977e-06*[MNPVC]*[MNPVC]+0.412714*sqrt([MNPVC])))>[MNGLTRK])&&((-0.0729502+0.79403*[MNPVC]-5.0*(0.032005+0.00372503*[MNPVC]-7.18977e-06*[MNPVC]*[MNPVC]+0.412714*sqrt([MNPVC])))<=[MNGLTRK])"},
  /* OO Run3   */ {"((180.584-0.211625*[CT0C]+0.00568101*[CT0C]*[CT0C]-20.9838*sqrt([CT0C])-2.5*(32.665+1.67341*[CT0C]+0.0113878*[CT0C]*[CT0C]-6.83271*sqrt([CT0C])-0.239428*[CT0C]*sqrt([CT0C])))<=[MNGLTRK])&&((-0.0533229+0.79235*[MNPVC]+5.0*(0.031512+0.0045874*[MNPVC]-1.06374e-05*[MNPVC]*[MNPVC]+0.407526*sqrt([MNPVC])))>[MNGLTRK])&&((-0.0533229+0.79235*[MNPVC]-5.0*(0.031512+0.0045874*[MNPVC]-1.06374e-05*[MNPVC]*[MNPVC]+0.407526*sqrt([MNPVC])))<=[MNGLTRK])"},
  /* pO Run3   */ {""}};

/// \brief The external names of the system types, in system type order: labels of the event selection tables
inline std::vector<std::string> getSystemExternalNames()
{
  std::vector<std::string> names;
  for (int isys = 0; isys < NoOfSystemTypes; ++isys) {
    names.emplace_back(systemExternalNamesMap.at(isys));
  }
  return names;
}

/// \brief The configuration names of the multiplicity sources, in multiplicity source order: labels of the event selection tables
inline std::vector<std::string> getMultiplicitySourceConfigNames()
{
  std::vector<std::string> names;
  for (int isrc = 0; isrc < NoOfMultiplicitySources; ++isrc) {
    names.emplace_back(multiplicitySourceConfigNamesMap.at(isrc));
  }
  return names;
}

/* The event selection cuts with systematic variants. Their names are full option paths, the group
   prefixes do not compose. Each one is configured as "default;variant1;variant2;..." and the code
   defaults have a single value: no variants unless configured. */
inline constexpr char CentMultEstimatorCutName[] = "cfgEventSelection.centMultEstimator";
inline constexpr char CentMultEstimatorCutDefault[] = "V0M";
inline constexpr char ZvtxRangeCutName[] = "cfgEventSelection.zvtxRange";
inline constexpr char ZvtxRangeCutDefault[] = "-7,7";

/// \brief The centrality/multiplicity estimator cut: each value is an estimator name, V0M, CL0, CL1, FV0A, FT0M, FT0A, FT0C, NTPV or NOCM (none).
/// It defines the centrality/multiplicity class of the collision
using CentMultEstimatorCut = o2::analysis::cutvariants::Cut<std::string, o2::analysis::cutvariants::CutKind::ClassEstimator, CentMultEstimatorCutName, CentMultEstimatorCutDefault>;
/// \brief The z vertex range cut: each value is a range "min,max" in cm, accepting min < zvtx < max
using ZvtxRangeCut = o2::analysis::cutvariants::Cut<std::string, o2::analysis::cutvariants::CutKind::Collision, ZvtxRangeCutName, ZvtxRangeCutDefault>;

/// \brief The occupancy selection configuration
struct DptDptOccupancySelection : o2::framework::ConfigurableGroup {
  std::string prefix = "cfgEventSelection.occupancySelection";
  o2::framework::Configurable<std::string> occupancyEstimation{"occupancyEstimation", "None", "Occupancy estimation: None, Tracks, FT0C. Default None"};
  o2::framework::Configurable<float> minOccupancy{"minOccupancy", 0.0f, "Minimum allowed occupancy. Depends on the occupancy estimation"};
  o2::framework::Configurable<float> maxOccupancy{"maxOccupancy", 1e6f, "Maximum allowed occupancy. Depends on the occupancy estimation"};
};

/// \brief The event selection configuration, owned by dpt-dpt-filter. It includes the event selection cuts with systematic variants.
/// The devices which need the variants declare it as a member of a plain struct, which is not registered as configurables,
/// and set its cuts up from the dpt-dpt-filter options: they get the same variant indexes
struct DptDptEventSelection : o2::framework::ConfigurableGroup {
  std::string prefix = "cfgEventSelection";
  o2::framework::Configurable<bool> fillQc{"fillQc", false, "Fill the quality control histograms. Default: false"};
  o2::framework::Configurable<int64_t> minOrbit{"minOrbit", -1, "Lowest orbit to track"};
  o2::framework::Configurable<int64_t> maxOrbit{"maxOrbit", INT64_MAX, "Highest orbit to track"};
  o2::framework::Configurable<std::string> rctSource{"rctSource", "None", "RCT selection source: None,CBT,CBT_hadronPID,CBT_electronPID,CBT_calo,CBT_muon,CBT_muon_glo. Default: None"};
  o2::framework::Configurable<o2::framework::LabeledArray<float>> multiplicityUpperLimit{"multiplicityUpperLimit", {MultiplicityUpperLimitBase[0], NoOfSystemTypes, NoOfMultiplicitySources, getSystemExternalNames(), getMultiplicitySourceConfigNames()}, "Upper limits for the multiplicity observables"};
  o2::framework::Configurable<o2::framework::LabeledArray<std::string>> multiplicitiesExclusionFormula{"multiplicitiesExclusionFormula", {multiplicityCentralityCorrelationsFormulaBase[0], NoOfSystemTypes, 1, getSystemExternalNames(), {"Exclusion formula"}}, "Formula for excluding outliers of the multiplicities correlations. Use any parameter from centMultCorrelationsParamsMap"};
  o2::framework::Configurable<std::string> triggSel{"triggSel", "mb+nocollintrstd+nocollinrofstd+nosamebunchpup+isvtxitstpc+gooditslayerall", "Trigger selection: check \'triggerSelectionBitsMap\' for options. Default: mb+nocollintrstd+nocollinrofstd+nosamebunchpup+isvtxitstpc+gooditslayerall"};
  DptDptOccupancySelection occupancySelection;
  CentMultEstimatorCut centMultEstimator;
  ZvtxRangeCut zvtxRange;
};

/// \brief The family of the percentiles of a centrality/multiplicity estimator
enum CentMultEstimatorFamily {
  CentMultNoFamily = 0, ///< no percentile: no estimator (CentMultNOCM)
  CentMultRun12Family,  ///< Run 1/2 percentiles, from the Run 2 centrality tables
  CentMultRun3Family    ///< Run 3 percentiles, from the Run 3 centrality tables
};

/// \brief The family of the percentiles of the given centrality/multiplicity estimator
inline CentMultEstimatorFamily getCentMultEstimatorFamily(CentMultEstimatorType centMultEstimator)
{
  switch (centMultEstimator) {
    case CentMultV0M:
    case CentMultCL0:
    case CentMultCL1:
      return CentMultRun12Family;
    case CentMultFV0A:
    case CentMultFT0M:
    case CentMultFT0A:
    case CentMultFT0C:
    case CentMultNTPV:
      return CentMultRun3Family;
    default:
      return CentMultNoFamily;
  }
}

/// \brief The centrality/multiplicity estimators of the values of the centrality/multiplicity estimator cut, default first.
/// With variants, every estimator has to give a percentile of the same family as the default one, Run 3 or Run 1/2:
/// the centrality/multiplicity class boundaries are shared
inline std::vector<CentMultEstimatorType> getCentMultEstimators(CentMultEstimatorCut const& centMultEstimatorCut)
{
  std::vector<CentMultEstimatorType> centMultEstimators;
  for (std::size_t k = 0; k < centMultEstimatorCut.size(); ++k) {
    centMultEstimators.push_back(getCentMultEstimator(centMultEstimatorCut[k]));
    CentMultEstimatorFamily family = getCentMultEstimatorFamily(centMultEstimators[k]);
    if (centMultEstimatorCut.hasVariants() && (family == CentMultNoFamily || family != getCentMultEstimatorFamily(centMultEstimators[0]))) {
      LOGF(fatal, "Cut %s: estimator '%s' does not give a percentile of the same family as the default '%s': the class boundaries are shared", CentMultEstimatorCutName, centMultEstimatorCut[k], centMultEstimatorCut[0]);
    }
  }
  return centMultEstimators;
}

/// \brief The z vertex ranges of the values of the z vertex range cut, default first
inline std::vector<ZvtxRange> getZvtxRanges(ZvtxRangeCut const& zvtxRangeCut)
{
  using namespace o2::analysis::cutvariants;
  constexpr std::size_t NoOfRangeLimits = 2;
  std::vector<ZvtxRange> zvtxRanges;
  for (std::size_t k = 0; k < zvtxRangeCut.size(); ++k) {
    auto limits = splitValues(ZvtxRangeCutName, zvtxRangeCut[k], ',');
    if (limits.size() != NoOfRangeLimits) {
      LOGF(fatal, "Cut %s: value '%s' is not a range 'min,max'", ZvtxRangeCutName, zvtxRangeCut[k]);
    }
    ZvtxRange zvtxRange{parseValue<float>(ZvtxRangeCutName, limits[0]), parseValue<float>(ZvtxRangeCutName, limits[1])};
    if (!(zvtxRange.min < zvtxRange.max)) {
      LOGF(fatal, "Cut %s: range '%s' is empty", ZvtxRangeCutName, zvtxRangeCut[k]);
    }
    zvtxRanges.push_back(zvtxRange);
  }
  return zvtxRanges;
}

/// \brief Checks that every z vertex range is on the z vertex binning: within it, which has to cover the loosest range,
/// and with its limits on bin edges. The number of bins of each range is then its whole number of bins of the bin width
inline void checkZvtxRangesOnBinning(std::vector<ZvtxRange> const& zvtxRanges, float zvtxBinningMin, float zvtxBinningMax, float zvtxBinWidth)
{
  for (auto const& zvtxRange : zvtxRanges) {
    if (zvtxRange.min < zvtxBinningMin || zvtxBinningMax < zvtxRange.max) {
      LOGF(fatal, "Cut %s: range %.2f,%.2f is outside the z vertex binning [%.2f, %.2f], which has to cover the loosest range", ZvtxRangeCutName, zvtxRange.min, zvtxRange.max, zvtxBinningMin, zvtxBinningMax);
    }
    if (!isWholeNoOfZvtxBins(zvtxRange.min - zvtxBinningMin, zvtxBinWidth) || !isWholeNoOfZvtxBins(zvtxRange.max - zvtxBinningMin, zvtxBinWidth)) {
      LOGF(fatal, "Cut %s: range %.2f,%.2f limits are not on the %.2f cm bin edges of the z vertex binning from %.2f", ZvtxRangeCutName, zvtxRange.min, zvtxRange.max, zvtxBinWidth, zvtxBinningMin);
    }
  }
}

/// \brief The centrality/multiplicity classes of a class specification "min-max,min-max,...", as cfgCentSpec
/// The class code of a percentile follows the rule the correlations task applies: the first class with
/// percentile < max, if percentile >= min, plus one. Zero if the percentile is outside every class
struct CentMultClasses {
  std::vector<float> min;
  std::vector<float> max;

  explicit CentMultClasses(std::string const& centMultClassesSpec)
  {
    auto tokens = TString(centMultClassesSpec.c_str()).Tokenize(",");
    for (int i = 0; i < tokens->GetEntries(); ++i) {
      float cmmin = 0.0f;
      float cmmax = 0.0f;
      sscanf(tokens->At(i)->GetName(), "%f-%f", &cmmin, &cmmax);
      min.push_back(cmmin);
      max.push_back(cmmax);
    }
    delete tokens;
    if (min.empty() || static_cast<uint64_t>(min.size()) > o2::analysis::cutvariants::CutRegistry::FieldMask) {
      LOGF(fatal, "Centrality/multiplicity classes '%s': %d classes, between 1 and %d supported", centMultClassesSpec.c_str(), static_cast<int>(min.size()), static_cast<int>(o2::analysis::cutvariants::CutRegistry::FieldMask));
    }
  }

  int size() const { return static_cast<int>(min.size()); }

  int classCode(float centmult) const
  {
    for (std::size_t i = 0; i < max.size(); ++i) {
      if (centmult < max[i]) {
        return (centmult < min[i]) ? 0 : static_cast<int>(i) + 1;
      }
    }
    return 0;
  }
};

} // namespace dptdptfilter
} // namespace analysis
} // namespace o2

#endif // PWGCF_TABLEPRODUCER_DPTDPTFILTER_H_
