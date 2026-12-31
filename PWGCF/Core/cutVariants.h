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

/// \file cutVariants.h
/// \brief Cuts with systematic variants, configured as ConfigurableGroups, and the 64-bit
///        collision and track words that pass the accepted variants to the consumers.
/// \author victor.gonzalez.sebastian@gmail.com
///
/// Every cut is one ConfigurableGroup holding a single option. For Cut it is a string,
/// `<cut name>.values`, written as "default;variant1;variant2;...". For TableCut (for example the
/// PID windows) it is a LabeledArray<std::string>, `<cut name>.table`, each cell written the same
/// way. A cut with a single value has no variants.
/// The value type (int, float, bool, std::string, or std::vector<float> written as a comma list)
/// and the kind of the cut are template parameters, so they cannot be changed from the
/// configuration. Kinds: collision, class estimator (a collision cut that also defines the
/// multiplicity/centrality class), track quality, PID, correction (selects nothing: the consumer
/// applies another correction set) and fixed (a single value, more is fatal).
///
/// Variants change one cut at a time, except for tied cuts. All the PID cuts of the species in use
/// are tied, and cuts of the same kind can be tied by declaring the same lockstep group (for example
/// the DCAxy and DCAz limits): the k-th variant of a tied set takes the (k+1)-th value of every one
/// of its cuts. They must therefore all have the same number of values (strict rule: nothing is
/// filled in).
///
/// A cut whose value type is std::optional<int> or std::optional<float> accepts empty values:
/// "; 120" is a default without value (not set) and one variant with the value 120.
///
/// CutRegistry assigns the variant indexes at init, once the configured values are known,
/// sorting the cuts by (kind, name). Any device that registers the same cuts with the same
/// values gets the same indexes, whatever the order in which the cuts are declared.

#ifndef PWGCF_CORE_CUTVARIANTS_H_
#define PWGCF_CORE_CUTVARIANTS_H_

#include <Framework/Array2D.h>
#include <Framework/Configurable.h>
#include <Framework/Logger.h>
#include <Framework/StructToTuple.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <map>
#include <numeric>
#include <optional>
#include <set>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>

namespace o2::analysis::cutvariants
{

enum class CutKind : int {
  Collision = 0,
  TrackQuality = 1,
  Pid = 2,
  Fixed = 3,          ///< single value, never varied
  ClassEstimator = 4, ///< collision-level cut that also defines the multiplicity/centrality class
  Correction = 5      ///< selects nothing: its variants are the default selection with another correction set
};

/// Order of the kinds in the variant indexes: collision, class estimator, track quality, PID, correction
inline int kindRank(CutKind kind)
{
  switch (kind) {
    case CutKind::Collision:
      return 0;
    case CutKind::ClassEstimator:
      return 1;
    case CutKind::TrackQuality:
      return 2;
    case CutKind::Pid:
      return 3;
    case CutKind::Correction:
      return 4;
    case CutKind::Fixed:
      return 5;
  }
  return 6;
}

/// Kind used for the variant masks: a class-estimator variant is a collision variant
inline CutKind maskKind(CutKind kind)
{
  return (kind == CutKind::ClassEstimator) ? CutKind::Collision : kind;
}

inline const char* kindName(CutKind kind)
{
  switch (kind) {
    case CutKind::Collision:
      return "collision";
    case CutKind::TrackQuality:
      return "track quality";
    case CutKind::Pid:
      return "PID";
    case CutKind::Fixed:
      return "fixed";
    case CutKind::ClassEstimator:
      return "class estim.";
    case CutKind::Correction:
      return "correction";
  }
  return "unknown";
}

/// Whether a value type is std::optional<...>: its values can be empty, meaning not set
template <typename T>
struct IsOptionalValue : std::false_type {
};
template <typename T>
struct IsOptionalValue<std::optional<T>> : std::true_type {
};

/// No lockstep group: the cut varies on its own
inline constexpr char NoLockstep[] = "";

/// The name of the lockstep group of all the PID cuts
inline constexpr char PidLockstep[] = "pid";

/// Splits "a;b;c" into its tokens, trimming blanks around each of them. Empty tokens are fatal
/// unless `allowEmpty`, as for the cuts with optional values.
inline std::vector<std::string> splitValues(std::string const& cutName, std::string const& spec, char separator = ';', bool allowEmpty = false)
{
  std::vector<std::string> tokens;
  std::size_t start = 0;
  while (true) {
    std::size_t end = spec.find(separator, start);
    std::string token = spec.substr(start, end == std::string::npos ? std::string::npos : end - start);
    std::size_t first = token.find_first_not_of(" \t");
    std::size_t last = token.find_last_not_of(" \t");
    token = (first == std::string::npos) ? std::string{} : token.substr(first, last - first + 1);
    if (token.empty() && !allowEmpty) {
      LOGF(fatal, "Cut %s: empty value at position %d in '%s'", cutName, static_cast<int>(tokens.size()), spec);
    }
    tokens.push_back(token);
    if (end == std::string::npos) {
      break;
    }
    start = end + 1;
  }
  return tokens;
}

/// Converts one token into the value type of the cut. A token that does not parse completely is fatal.
template <typename T>
T parseValue(std::string const& cutName, std::string const& token)
{
  if constexpr (IsOptionalValue<T>::value) {
    /* an empty token is a value not set */
    if (token.empty()) {
      return std::nullopt;
    }
    return parseValue<typename T::value_type>(cutName, token);
  } else if constexpr (std::is_same_v<T, std::string>) {
    return token;
  } else if constexpr (std::is_same_v<T, bool>) {
    if (token == "true" || token == "1") {
      return true;
    }
    if (token != "false" && token != "0") {
      LOGF(fatal, "Cut %s: cannot convert '%s' to bool, use true, false, 1 or 0", cutName, token);
    }
    return false;
  } else if constexpr (std::is_same_v<T, std::vector<float>>) {
    std::vector<float> entries;
    for (auto const& entry : splitValues(cutName, token, ',')) {
      entries.push_back(parseValue<float>(cutName, entry));
    }
    return entries;
  } else {
    static_assert(std::is_same_v<T, int> || std::is_same_v<T, float>, "Cut values can be int, float, bool, std::string, std::vector<float>, std::optional<int> or std::optional<float>");
    T value{};
    std::size_t used = 0;
    try {
      if constexpr (std::is_same_v<T, int>) {
        value = std::stoi(token, &used);
      } else {
        value = std::stof(token, &used);
      }
    } catch (...) {
      used = 0;
    }
    if (used != token.size()) {
      LOGF(fatal, "Cut %s: cannot convert '%s' to the type of the cut", cutName, token);
    }
    return value;
  }
}

/// Registry of the cuts of one device: assigns and resolves the variant indexes.
/// Only static functions: the state lives in one function-local static per process (per device).
class CutRegistry
{
 public:
  static constexpr int MaxVariants = 64;             ///< width of the variant bit masks
  static constexpr int MaxTrackQualityVariants = 10; ///< accept flags in the track word
  static constexpr int MaxPidVariants = 12;          ///< species slots in the track word
  static constexpr int FieldBits = 4;                ///< bits of a species or class field in the words
  static constexpr uint64_t FieldMask = 0xF;         ///< mask of a species or class field

  static void reset() { state() = State{}; }

  /// Registers a cut with its configured values (as tokens) and its lockstep group (empty: none;
  /// the PID cuts are always in the PID group). Returns its id in the registry.
  static int add(std::string const& name, CutKind kind, std::vector<std::string> const& tokens, std::string const& lockstep = NoLockstep)
  {
    auto& s = state();
    if (s.finalized) {
      LOGF(fatal, "Cut %s registered after the variant indexes were assigned", name);
    }
    for (auto const& entry : s.entries) {
      if (entry.name == name) {
        LOGF(fatal, "Cut %s registered twice", name);
      }
    }
    if (kind == CutKind::Pid && !lockstep.empty() && lockstep != PidLockstep) {
      LOGF(fatal, "Cut %s: the PID cuts are tied in the PID group, lockstep group %s not allowed", name, lockstep);
    }
    if ((kind == CutKind::ClassEstimator || kind == CutKind::Fixed) && !lockstep.empty()) {
      LOGF(fatal, "Cut %s: a %s cut cannot be tied to other cuts", name, kindName(kind));
    }
    /* a value not set (optional values) is shown as "unset" in the variant descriptions */
    std::vector<std::string> shownTokens;
    for (auto const& token : tokens) {
      shownTokens.push_back(token.empty() ? std::string{"unset"} : token);
    }
    std::string group = (kind == CutKind::Pid) ? std::string{PidLockstep} : lockstep;
    s.entries.push_back(Entry{name, kind, shownTokens, std::vector<int>(tokens.size(), 0), group});
    return static_cast<int>(s.entries.size()) - 1;
  }

  /// Checks the tied groups, assigns the variant indexes and checks the capacity limits.
  static void finalize()
  {
    auto& s = state();
    /* the cuts of a tied group advance in lockstep: same kind and same number of values */
    std::map<std::string, std::vector<int>> groups;
    for (std::size_t i = 0; i < s.entries.size(); ++i) {
      if (!s.entries[i].group.empty()) {
        groups[s.entries[i].group].push_back(static_cast<int>(i));
      }
    }
    for (auto const& [group, members] : groups) {
      std::string counts;
      bool sameCount = true;
      for (const auto& i : members) {
        auto const& entry = s.entries[i];
        counts += (counts.empty() ? "" : ", ") + entry.name + ": " + std::to_string(entry.tokens.size());
        sameCount = sameCount && (entry.tokens.size() == s.entries[members[0]].tokens.size());
        if (entry.kind != s.entries[members[0]].kind) {
          LOGF(fatal, "Cuts %s and %s of the lockstep group %s are of different kinds", entry.name, s.entries[members[0]].name, group);
        }
      }
      if (!sameCount) {
        if (group == PidLockstep) {
          LOGF(fatal, "All PID cuts of the species in use must have the same number of values. Values per PID cut: %s", counts);
        }
        LOGF(fatal, "All cuts of the lockstep group %s must have the same number of values. Values per cut: %s", group, counts);
      }
    }
    s.nPidValues = groups.contains(PidLockstep) ? static_cast<int>(s.entries[groups[PidLockstep][0]].tokens.size()) : 1;

    /* canonical order, independent of the declaration order: by kind, then by name */
    std::vector<int> order(s.entries.size());
    std::iota(order.begin(), order.end(), 0);
    std::sort(order.begin(), order.end(), [&s](int a, int b) {
      auto const& ea = s.entries[a];
      auto const& eb = s.entries[b];
      return (ea.kind != eb.kind) ? (kindRank(ea.kind) < kindRank(eb.kind)) : (ea.name < eb.name);
    });

    /* short identifying name of each cut: the last component of its option path, or the whole
       path ('.' -> '_') when two cuts share that last component; only [A-Za-z0-9_] are kept */
    auto sanitize = [](std::string name) {
      for (auto& c : name) {
        if (!((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_')) {
          c = '_';
        }
      }
      return name;
    };
    auto lastComponent = [](std::string const& name) {
      std::size_t dot = name.rfind('.');
      return (dot == std::string::npos) ? name : name.substr(dot + 1);
    };
    for (auto& entry : s.entries) {
      std::string shortName = lastComponent(entry.name);
      int nSame = 0;
      for (auto const& other : s.entries) {
        nSame += (lastComponent(other.name) == shortName) ? 1 : 0;
      }
      entry.tag = sanitize(nSame > 1 ? entry.name : shortName);
    }

    auto newVariant = [&s](std::string const& tag, std::string const& name, CutKind kind, int pidValue) {
      int index = static_cast<int>(s.variantNames.size());
      s.variantTags.push_back(tag);
      s.variantNames.push_back(name);
      s.nibbleOfVariant.push_back(pidValue); // species nibble of the track word: k for the k-th PID variant, 0 otherwise
      s.flagOfVariant.push_back(0);          // accept flag of the track word: assigned below for track-quality variants
      s.classFieldOfVariant.push_back(0);    // class field of the collision word: assigned below for class-estimator variants
      s.variantKinds.push_back(kind);
      s.pidValueOfVariant.push_back(pidValue);
      if (index < MaxVariants) {
        s.kindMasks[static_cast<int>(maskKind(kind))] |= (uint64_t{1} << index);
      }
      return index;
    };

    int nQualityFlags = 0;
    newVariant("default", "default", CutKind::Collision, 0); // index 0, the default selection
    std::set<std::string> doneGroups;
    for (const auto& i : order) {
      auto& entry = s.entries[i];
      if (entry.group.empty()) {
        /* a cut on its own: one variant per non-default value */
        for (std::size_t k = 1; k < entry.tokens.size(); ++k) {
          entry.variantIndex[k] = newVariant(entry.tag + "_" + std::to_string(k), entry.name + "[" + std::to_string(k) + "]=" + entry.tokens[k], entry.kind, 0);
          if (entry.kind == CutKind::TrackQuality) {
            s.flagOfVariant[entry.variantIndex[k]] = ++nQualityFlags;
          }
          if (entry.kind == CutKind::ClassEstimator) {
            s.classFieldOfVariant[entry.variantIndex[k]] = static_cast<int>(k);
          }
        }
      } else if (doneGroups.insert(entry.group).second) {
        /* a tied group, at the place of its first cut: one variant per non-default value, shared by all its cuts */
        auto const& members = groups[entry.group];
        for (std::size_t k = 1; k < entry.tokens.size(); ++k) {
          std::string description = entry.group + "[" + std::to_string(k) + "]:";
          for (const auto& m : order) {
            if (s.entries[m].group == entry.group) {
              description += " " + s.entries[m].name + "=" + s.entries[m].tokens[k];
            }
          }
          int pidValue = (entry.kind == CutKind::Pid) ? static_cast<int>(k) : 0;
          int index = newVariant(sanitize(lastComponent(entry.group)) + "_" + std::to_string(k), description, entry.kind, pidValue);
          if (entry.kind == CutKind::TrackQuality) {
            s.flagOfVariant[index] = ++nQualityFlags;
          }
          for (const auto& m : members) {
            s.entries[m].variantIndex[k] = index;
          }
        }
      }
    }

    /* the class estimator: at most one cut; one class field per value of it */
    s.nClassFields = 0;
    for (auto const& entry : s.entries) {
      if (entry.kind == CutKind::ClassEstimator) {
        if (s.nClassFields != 0) {
          LOGF(fatal, "More than one class-estimator cut registered: %s and another one", entry.name);
        }
        s.nClassFields = static_cast<int>(entry.tokens.size());
      }
    }

    /* capacity of the collision and track words */
    int nQuality = 0;
    for (const auto& kind : s.variantKinds) {
      nQuality += (kind == CutKind::TrackQuality) ? 1 : 0;
    }
    int maskBits = MaxVariants - FieldBits * s.nClassFields;
    if (static_cast<int>(s.variantNames.size()) > maskBits) {
      LOGF(fatal, "%d variants configured, at most %d supported with %d class field(s) in the collision word", static_cast<int>(s.variantNames.size()), maskBits, s.nClassFields);
    }
    if (nQuality > MaxTrackQualityVariants) {
      LOGF(fatal, "%d track-quality variants configured, at most %d supported", nQuality, MaxTrackQualityVariants);
    }
    if (s.nPidValues - 1 > MaxPidVariants) {
      LOGF(fatal, "%d PID variants configured, at most %d supported", s.nPidValues - 1, MaxPidVariants);
    }
    s.finalized = true;
  }

  /// Accepted variants from the pass masks of the cuts of one stage (bit k of a mask: value k passes).
  /// One change at a time: variant (cut c, value k) is accepted when value k of c passes and every
  /// other cut passes at its default. So, with F the cuts failing their default:
  /// |F| >= 2 -> nothing; |F| == 1 -> only the passing variants of that cut; |F| == 0 -> the default
  /// and the passing variants of every cut.
  /// The cuts of a tied group count as one cut: a value passes if it passes for all of them, so
  /// the results of all the cuts of a group have to be given.
  static uint64_t combine(std::vector<std::pair<int, uint64_t>> const& cutResults)
  {
    auto const& s = state();
    /* one result per cut on its own and per tied group */
    std::vector<std::pair<int, uint64_t>> results;
    std::map<std::string, std::size_t> groupSlot;
    for (auto const& [id, mask] : cutResults) {
      auto const& group = s.entries[id].group;
      if (group.empty()) {
        results.emplace_back(id, mask);
      } else if (auto slot = groupSlot.find(group); slot == groupSlot.end()) {
        groupSlot[group] = results.size();
        results.emplace_back(id, mask);
      } else {
        results[slot->second].second &= mask;
      }
    }
    int nFailing = 0;
    int failing = -1;
    for (auto const& [id, mask] : results) {
      if ((mask & 1) == 0) {
        ++nFailing;
        failing = id;
      }
    }
    if (nFailing > 1) {
      return 0;
    }
    uint64_t accepted = (nFailing == 0) ? 1 : 0;
    for (auto const& [id, mask] : results) {
      if (nFailing == 1 && id != failing) {
        continue;
      }
      auto const& entry = s.entries[id];
      for (std::size_t k = 1; k < entry.tokens.size(); ++k) {
        if ((mask >> k) & 1) {
          accepted |= (uint64_t{1} << entry.variantIndex[k]);
        }
      }
    }
    return accepted;
  }

  /// Collision variant mask: collision-only variants from the event cuts; track-quality, PID and
  /// correction variants follow the default event selection.
  static uint64_t collisionVariants(std::vector<std::pair<int, uint64_t>> const& eventResults)
  {
    return expandCollisionVariants(combine(eventResults));
  }

  /// From the mask of the collision-only variants to the acceptance in every variant: the track-quality,
  /// PID and correction variants follow the default event selection. A consumer whose registry also holds
  /// the track cuts reads with it the collision word written by a device that registered only the event
  /// cuts: the collision-only variants come first in both registries, at the same indexes.
  static uint64_t expandCollisionVariants(uint64_t collisionOnlyMask)
  {
    return (collisionOnlyMask & 1) ? (collisionOnlyMask | kindMask(CutKind::TrackQuality) | kindMask(CutKind::Pid) | kindMask(CutKind::Correction)) : collisionOnlyMask;
  }

  /// Track acceptance per variant: track-quality variants from the quality cuts; collision-only,
  /// PID and correction variants follow the default track-quality selection (PID then decides the species).
  static uint64_t trackVariants(std::vector<std::pair<int, uint64_t>> const& qualityResults)
  {
    return expandTrackVariants(combine(qualityResults));
  }

  /// From the combined track-quality mask to the acceptance in every variant
  static uint64_t expandTrackVariants(uint64_t qualityMask)
  {
    return (qualityMask & 1) ? (qualityMask | kindMask(CutKind::Collision) | kindMask(CutKind::Pid) | kindMask(CutKind::Correction)) : qualityMask;
  }

  static int nVariants() { return static_cast<int>(state().variantNames.size()); }
  /// Identifying name of a variant, usable as a directory or list name: "default", "<cut>_<k>", "pid_<k>"
  static std::string const& variantTag(int variant) { return state().variantTags[variant]; }
  /// Full description of a variant: the cut option path and its value
  static std::string const& variantName(int variant) { return state().variantNames[variant]; }
  static CutKind variantKind(int variant) { return state().variantKinds[variant]; }
  /// Which value of the PID cuts a variant uses: k for the k-th PID variant, 0 (default) otherwise
  static int pidValueOfVariant(int variant) { return state().pidValueOfVariant[variant]; }
  static int nPidValues() { return state().nPidValues; }
  /// Track word: the species nibble (k for the k-th PID variant, 0 otherwise) and the accept flag
  /// (f for the f-th track-quality variant, 0 = default track quality otherwise) a variant reads
  static int nibbleOfVariant(int variant) { return state().nibbleOfVariant[variant]; }
  static int flagOfVariant(int variant) { return state().flagOfVariant[variant]; }
  /// Collision word: the class field a variant reads (k for the k-th class-estimator variant, 0 otherwise),
  /// and the number of class fields (the number of values of the class estimator; 0 without one)
  static int classFieldOfVariant(int variant) { return state().classFieldOfVariant[variant]; }
  static int nClassFields() { return state().nClassFields; }
  static uint64_t kindMask(CutKind kind) { return state().kindMasks[static_cast<int>(kind)]; }
  static int variantIndex(int id, int value) { return state().entries[id].variantIndex[value]; }
  /// Which value of cut `id` variant `variant` uses: k if the variant is value k of that cut (or the
  /// k-th PID variant and the cut is a PID cut), 0 (the default) otherwise. For example, the
  /// correction set a consumer applies in a variant.
  static int valueIndexOf(int id, int variant)
  {
    auto const& entry = state().entries[id];
    for (std::size_t k = 1; k < entry.variantIndex.size(); ++k) {
      if (entry.variantIndex[k] == variant) {
        return static_cast<int>(k);
      }
    }
    return 0;
  }

  static void print()
  {
    auto const& s = state();
    LOGF(info, "Cut variants: %d (default included)", nVariants());
    for (int v = 0; v < nVariants(); ++v) {
      LOGF(info, "  variant %2d  %-13s  %-14s  %s", v, v == 0 ? "-" : kindName(s.variantKinds[v]), s.variantTags[v], s.variantNames[v]);
    }
  }

 private:
  struct Entry {
    std::string name;
    CutKind kind;
    std::vector<std::string> tokens;
    std::vector<int> variantIndex; ///< variant index of each value; 0 for the default value
    std::string group = "";        ///< tied group: empty for a cut on its own, "pid" for the PID cuts
    std::string tag = "";          ///< short identifying name, assigned at finalize
  };
  struct State {
    std::vector<Entry> entries;
    std::vector<std::string> variantTags;
    std::vector<std::string> variantNames;
    std::vector<CutKind> variantKinds;
    std::vector<int> pidValueOfVariant;
    std::vector<int> nibbleOfVariant;
    std::vector<int> flagOfVariant;
    std::vector<int> classFieldOfVariant;
    int nClassFields = 0;
    int nPidValues = 1;
    std::array<uint64_t, 6> kindMasks = {0, 0, 0, 0, 0, 0};
    bool finalized = false;
  };
  static State& state()
  {
    static State s;
    return s;
  }
};

/// One cut with its variants, as a ConfigurableGroup.
/// Keep it an aggregate with ConfigurableGroup as its only base (no constructors, no virtual
/// functions, no second base class): DPL finds the group members by brace-initialization counting.
/// `Name` must be the full option path: the prefixes of enclosing groups are not prepended.
/// `Length` (vector-valued cuts only): required number of entries of every value; 0 = not checked.
/// `Lockstep`: the lockstep group the cut is tied to, NoLockstep (default) for a cut on its own.
template <typename T, CutKind Kind, auto& Name, auto& Default, std::size_t Length = 0, auto& Lockstep = NoLockstep>
struct Cut : o2::framework::ConfigurableGroup {
  static constexpr bool IsCutWithVariants = true;
  using OptionType = std::string;

  std::string prefix = Name;
  o2::framework::Configurable<std::string> values{"values", Default, "Default value first, then one value per variant, separated by ';'"};
  std::vector<T> parsed = {}; ///< parsed values: not a Configurable, ignored by DPL
  int registryId = -1;        ///< id in CutRegistry; -1 if not registered (fixed cuts, unused PID species)

  static std::string optionName() { return std::string(Name) + ".values"; }
  static constexpr CutKind kind() { return Kind; }
  OptionType const& configured() const { return values.value; }

  /// Parses the configured string and, unless told not to, registers the cut.
  /// Fixed cuts accept a single value and are never registered: they have no variants.
  void setup(std::string const& spec, bool registerIt = true)
  {
    auto tokens = splitValues(Name, spec, ';', IsOptionalValue<T>::value);
    if (Kind == CutKind::Fixed && tokens.size() > 1) {
      LOGF(fatal, "Cut %s is fixed: it takes a single value, %d given in '%s'", Name, static_cast<int>(tokens.size()), spec);
    }
    parsed.clear();
    for (auto const& token : tokens) {
      parsed.push_back(parseValue<T>(Name, token));
      if constexpr (Length > 0) {
        static_assert(std::is_same_v<T, std::vector<float>>, "Only vector-valued cuts have a length");
        if (parsed.back().size() != Length) {
          LOGF(fatal, "Cut %s: value '%s' has %d entries, %d required", Name, token, static_cast<int>(parsed.back().size()), static_cast<int>(Length));
        }
      }
    }
    registryId = (Kind != CutKind::Fixed && registerIt) ? CutRegistry::add(Name, Kind, tokens, Lockstep) : -1;
  }

  std::size_t size() const { return parsed.size(); }
  bool hasVariants() const { return parsed.size() > 1; }
  typename std::vector<T>::const_reference operator[](std::size_t k) const { return parsed[k]; }

  /// Pass mask over the values: bit k set if `passes(value k)` is true
  template <typename Predicate>
  uint64_t evaluate(Predicate&& passes) const
  {
    uint64_t mask = 0;
    for (std::size_t k = 0; k < parsed.size(); ++k) {
      if (passes(parsed[k])) {
        mask |= (uint64_t{1} << k);
      }
    }
    return mask;
  }

  /// Pass mask over the values, for predicates that need the value index (pre-parsed data)
  template <typename Predicate>
  uint64_t evaluateIndex(Predicate&& passes) const
  {
    uint64_t mask = 0;
    for (std::size_t k = 0; k < parsed.size(); ++k) {
      if (passes(k)) {
        mask |= (uint64_t{1} << k);
      }
    }
    return mask;
  }

  /// The pass mask tagged with the cut id, as CutRegistry::combine expects it
  std::pair<int, uint64_t> tag(uint64_t mask) const { return {registryId, mask}; }
};

/// A PID cut held as a table of strings, LabeledArray<std::string>: fixed rows and columns, each
/// cell "default;variant1;...". Shown in Hyperloop as a grid, one labelled box per cell.
/// Strict rule: every cell has the same number of values (a disabled entry is written "0;0").
/// The value k of the cut is the matrix of the k-th value of every cell: parsed[k][row][column].
/// Same aggregate constraints as Cut. `Name` is the full option path; the option is `<Name>.table`.
template <CutKind Kind, auto& Name, auto& Defaults, auto& RowLabels, auto& ColumnLabels>
struct TableCut : o2::framework::ConfigurableGroup {
  static constexpr bool IsCutWithVariants = true;
  using OptionType = o2::framework::LabeledArray<std::string>;
  using Matrix = std::vector<std::vector<float>>;

  std::string prefix = Name;
  o2::framework::Configurable<OptionType> table{"table",
                                                {&Defaults[0][0], static_cast<uint32_t>(RowLabels.size()), static_cast<uint32_t>(ColumnLabels.size()), RowLabels, ColumnLabels},
                                                "Each cell: default value first, then one value per variant, separated by ';'"};
  std::vector<Matrix> parsed = {}; ///< parsed[k][row][column]: not a Configurable, ignored by DPL
  int registryId = -1;             ///< id in CutRegistry; -1 if not registered (unused PID species)

  static std::string optionName() { return std::string(Name) + ".table"; }
  static constexpr CutKind kind() { return Kind; }
  OptionType const& configured() const { return table.value; }

  /// Parses the configured table and, unless told not to, registers the cut
  void setup(OptionType const& configuredTable, bool registerIt = true)
  {
    std::size_t nRows = RowLabels.size();
    std::size_t nColumns = ColumnLabels.size();
    if (configuredTable.rows() != nRows || configuredTable.cols() != nColumns) {
      LOGF(fatal, "Cut %s: the table is %dx%d, %dx%d required", Name, static_cast<int>(configuredTable.rows()), static_cast<int>(configuredTable.cols()), static_cast<int>(nRows), static_cast<int>(nColumns));
    }
    /* a table configured without labels (as Hyperloop stores them) takes the ones of the code */
    bool withLabels = !configuredTable.getLabelsRows().empty() || !configuredTable.getLabelsCols().empty();
    if (withLabels && (configuredTable.getLabelsRows() != RowLabels || configuredTable.getLabelsCols() != ColumnLabels)) {
      LOGF(fatal, "Cut %s: the row or column labels of the table differ from the ones of the code", Name);
    }
    int nValues = -1;
    parsed.clear();
    for (std::size_t row = 0; row < nRows; ++row) {
      for (std::size_t column = 0; column < nColumns; ++column) {
        std::string cellName = std::string(Name) + "[" + RowLabels[row] + "][" + ColumnLabels[column] + "]";
        auto tokens = splitValues(cellName, configuredTable.get(row, column));
        if (nValues < 0) {
          nValues = static_cast<int>(tokens.size());
          parsed.assign(nValues, Matrix(nRows, std::vector<float>(nColumns, 0.f)));
        } else if (static_cast<int>(tokens.size()) != nValues) {
          LOGF(fatal, "Cut %s: %d values while the other cells have %d: every cell must have the same number of values", cellName, static_cast<int>(tokens.size()), nValues);
        }
        for (int k = 0; k < nValues; ++k) {
          parsed[k][row][column] = parseValue<float>(cellName, tokens[k]);
        }
      }
    }
    if (registerIt) {
      /* one description per value, for the variant descriptions: row(entry,entry,...) ... */
      std::vector<std::string> descriptions;
      for (int k = 0; k < nValues; ++k) {
        std::string description;
        for (std::size_t row = 0; row < nRows; ++row) {
          description += (row == 0 ? "" : " ") + RowLabels[row] + "(";
          for (std::size_t column = 0; column < nColumns; ++column) {
            description += (column == 0 ? "" : ",") + splitValues(Name, configuredTable.get(row, column))[k];
          }
          description += ")";
        }
        descriptions.push_back(description);
      }
      registryId = CutRegistry::add(Name, Kind, descriptions);
    } else {
      registryId = -1;
    }
  }

  std::size_t size() const { return parsed.size(); }
  bool hasVariants() const { return parsed.size() > 1; }
  Matrix const& operator[](std::size_t k) const { return parsed[k]; }
};

/// Applies `f` to every Cut member of a group
template <typename Group, typename F>
void forEachCut(Group& group, F&& f)
{
  o2::framework::homogeneous_apply_refs<true>([&f](auto& member) {
    if constexpr (requires { std::decay_t<decltype(member)>::IsCutWithVariants; }) {
      f(member);
    }
    return true;
  },
                                              group);
}

/// Applies `f(species, index)` to every species group (a group with IsPidSpecies) of a group, in declaration order
template <typename Group, typename F>
void forEachSpecies(Group& group, F&& f)
{
  int index = 0;
  o2::framework::homogeneous_apply_refs<true>([&f, &index](auto& member) {
    if constexpr (requires { std::decay_t<decltype(member)>::IsPidSpecies; }) {
      f(member, index++);
    }
    return true;
  },
                                              group);
}

/// The 64-bit collision word written by the filter in its joinable collision table:
///   low bits     the variant mask: bit v set if the collision is accepted in variant v
///   top 4F bits  F class fields, one per value of the class estimator; field f in bits
///                64-4(f+1) .. 64-4f-1, i.e. field 0 (default estimator) in bits 60-63
/// Class code: 1, 2, ... for the class the collision falls in; 0 = outside every class.
/// The mask has 64 - 4F bits. A collision accepted in no variant has the whole word set to 0.
/// In variant v the collision is in the class of field classFieldOfVariant(v).
struct CollisionWord {
  static int maskBits() { return CutRegistry::MaxVariants - CutRegistry::FieldBits * CutRegistry::nClassFields(); }
  /// first bit of class field f: the fields are filled from the top of the word
  static int fieldShift(int field) { return CutRegistry::MaxVariants - CutRegistry::FieldBits * (field + 1); }

  /// `classCodes[f]`: class code with value f of the class estimator
  template <typename ClassCodes>
  static uint64_t encode(uint64_t variantMask, ClassCodes const& classCodes)
  {
    if (variantMask == 0) {
      return 0;
    }
    uint64_t word = variantMask;
    for (int f = 0; f < CutRegistry::nClassFields(); ++f) {
      word |= (static_cast<uint64_t>(classCodes[f]) & CutRegistry::FieldMask) << fieldShift(f);
    }
    return word;
  }

  static uint64_t variantMask(uint64_t word)
  {
    int bits = maskBits();
    return (bits >= CutRegistry::MaxVariants) ? word : (word & ((uint64_t{1} << bits) - 1));
  }

  /// Class code of the collision in variant v; 0 = outside every class (or no class estimator)
  static int classCode(uint64_t word, int variant)
  {
    if (CutRegistry::nClassFields() == 0) {
      return 0;
    }
    int field = CutRegistry::classFieldOfVariant(variant);
    return static_cast<int>((word >> fieldShift(field)) & CutRegistry::FieldMask);
  }
};

/// The 64-bit track word written by the filter in its joinable track table:
///   bits  0- 3  species code with the default PID configuration (nibble 0)
///   bits 4k-4k+3 species code with the k-th PID configuration, k = 1..12 (nibbles 1..12)
///   bit  52      accept flag 0: the default track-quality selection
///   bits 53-62   accept flags 1..10: the track-quality variants
///   bit  63      sign, 1 = negative
/// Species code: 1, 2, ... among the used species; 0 = not identified. A track accepted in no
/// variant has the whole word set to 0. In variant v the track has the species of nibble
/// nibbleOfVariant(v) if accept flag flagOfVariant(v) is set, and none otherwise.
struct TrackWord {
  static constexpr int FlagsShift = 52;
  static constexpr int SignBit = 63;

  /// `qualityMask`: CutRegistry::combine of the track-quality cuts; `species[k]`: code with PID value k
  template <typename SpeciesCodes>
  static uint64_t encode(uint64_t qualityMask, SpeciesCodes const& species, bool negative)
  {
    uint64_t word = 0;
    for (int k = 0; k < CutRegistry::nPidValues(); ++k) {
      word |= (static_cast<uint64_t>(species[k]) & CutRegistry::FieldMask) << (CutRegistry::FieldBits * k);
    }
    for (int v = 0; v < CutRegistry::nVariants(); ++v) {
      if (v == 0 || CutRegistry::variantKind(v) == CutKind::TrackQuality) {
        if ((qualityMask >> v) & 1) {
          word |= uint64_t{1} << (FlagsShift + CutRegistry::flagOfVariant(v));
        }
      }
    }
    if (negative) {
      word |= uint64_t{1} << SignBit;
    }
    for (int v = 0; v < CutRegistry::nVariants(); ++v) {
      if (speciesCode(word, v) != 0) {
        return word;
      }
    }
    return 0; // accepted in no variant
  }

  /// The same species code and acceptance in every variant: the generator level, where neither the
  /// track quality nor the PID applies. The species code goes in every species nibble in use and every
  /// accept flag is set, so the word is read the same way as a reconstructed track word.
  /// `speciesCode` 0 (not accepted) gives the word 0.
  static uint64_t encodeIdentical(int speciesCode, bool negative)
  {
    if (speciesCode == 0) {
      return 0;
    }
    uint64_t word = 0;
    for (int k = 0; k < CutRegistry::nPidValues(); ++k) {
      word |= (static_cast<uint64_t>(speciesCode) & CutRegistry::FieldMask) << (CutRegistry::FieldBits * k);
    }
    for (int v = 0; v < CutRegistry::nVariants(); ++v) {
      if (v == 0 || CutRegistry::variantKind(v) == CutKind::TrackQuality) {
        word |= uint64_t{1} << (FlagsShift + CutRegistry::flagOfVariant(v));
      }
    }
    if (negative) {
      word |= uint64_t{1} << SignBit;
    }
    return word;
  }

  /// Species code of the track in variant v; 0 = rejected in that variant
  static int speciesCode(uint64_t word, int variant)
  {
    if (((word >> (FlagsShift + CutRegistry::flagOfVariant(variant))) & 1) == 0) {
      return 0;
    }
    return static_cast<int>((word >> (CutRegistry::FieldBits * CutRegistry::nibbleOfVariant(variant))) & CutRegistry::FieldMask);
  }

  static bool negative(uint64_t word) { return (word >> SignBit) & 1; }

  /// Track id in variant v (2 x (species code - 1) + charge), or -1 if rejected in that variant
  static int trackId(uint64_t word, int variant)
  {
    int code = speciesCode(word, variant);
    return (code == 0) ? -1 : 2 * (code - 1) + (negative(word) ? 1 : 0);
  }
};

/// Number of used species of a group of species groups (each with a fixed `useIt` cut)
template <typename Group>
int countUsedSpecies(Group const& group)
{
  int nUsed = 0;
  forEachSpecies(group, [&nUsed](auto const& species, int) { nUsed += species.useIt[0] ? 1 : 0; });
  return nUsed;
}

/// Sets up the cuts of one group, recursively: its Cut and TableCut members, its species groups
/// (fixed cuts first, which tell whether the species is in use; then its other cuts, registered
/// only for a species in use) and its nested groups
template <typename Source, typename Group>
void setupGroup(Source& source, Group& group)
{
  o2::framework::homogeneous_apply_refs<true>([&source](auto& member) {
    using Member = std::decay_t<decltype(member)>;
    if constexpr (requires { Member::IsCutWithVariants; }) {
      member.setup(source(member));
    } else if constexpr (requires { Member::IsPidSpecies; }) {
      forEachCut(member, [&source](auto& cut) {
        if constexpr (std::decay_t<decltype(cut)>::kind() == CutKind::Fixed) {
          cut.setup(source(cut));
        }
      });
      bool inUse = member.inUse();
      forEachCut(member, [&source, inUse](auto& cut) {
        if constexpr (std::decay_t<decltype(cut)>::kind() != CutKind::Fixed) {
          cut.setup(source(cut), inUse);
        }
      });
    } else if constexpr (std::is_base_of_v<o2::framework::ConfigurableGroup, Member>) {
      setupGroup(source, member);
    }
    return true;
  },
                                              group);
}

/// Sets up one argument of setupCuts: a cut given on its own, or a group of cuts
template <typename Source, typename GroupOrCut>
void setupGroupOrCut(Source& source, GroupOrCut& groupOrCut)
{
  if constexpr (requires { GroupOrCut::IsCutWithVariants; }) {
    groupOrCut.setup(source(groupOrCut));
  } else {
    setupGroup(source, groupOrCut);
  }
}

/// Registers all the cuts of the given groups, or cuts given on their own, and assigns the variant indexes.
/// `source(cut)` returns the configured option of a cut, of type `cut.OptionType`
/// (std::string for Cut, LabeledArray<std::string> for TableCut): the cut's own configurable in the
/// device that owns it, the owning device's option (getTaskOptionValue) in the others.
template <typename Source, typename... Groups>
void setupCuts(Source&& source, Groups&... groups)
{
  CutRegistry::reset();
  (setupGroupOrCut(source, groups), ...);
  CutRegistry::finalize();
}

} // namespace o2::analysis::cutvariants

#endif // PWGCF_CORE_CUTVARIANTS_H_
