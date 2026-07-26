#include "lang/GrammarCoupling.h"

#include <algorithm>
#include <map>

#include "lang/Events.h"
#include "lang/Grammaticalization.h"

namespace lang {

const char* wordOrderName(WordOrder w) {
  switch (w) {
    case WordOrder::SOV: return "SOV";
    case WordOrder::SVO: return "SVO";
    case WordOrder::VSO: return "VSO";
    case WordOrder::VOS: return "VOS";
    case WordOrder::OVS: return "OVS";
    case WordOrder::OSV: return "OSV";
  }
  return "?";
}

const char* caseName(GCase c) {
  switch (c) {
    case GCase::Nominative: return "nominative";
    case GCase::Accusative: return "accusative";
    case GCase::Genitive: return "genitive";
    case GCase::Dative: return "dative";
    case GCase::Ablative: return "ablative";
    case GCase::Locative: return "locative";
    case GCase::Instrumental: return "instrumental";
    case GCase::Vocative: return "vocative";
  }
  return "?";
}

const char* tenseSystemName(TenseSystem t) {
  switch (t) {
    case TenseSystem::None: return "no tense marking";
    case TenseSystem::PresentPast: return "present/past";
    case TenseSystem::PresentPastFuture: return "present/past/future";
  }
  return "?";
}

const char* articleSystemName(ArticleSystem a) {
  switch (a) {
    case ArticleSystem::None: return "none";
    case ArticleSystem::DefiniteOnly: return "definite only";
    case ArticleSystem::IndefiniteOnly: return "indefinite only";
    case ArticleSystem::Both: return "definite + indefinite";
  }
  return "?";
}

const char* grammaticalizationStageName(GrammaticalizationStage s) {
  switch (s) {
    case GrammaticalizationStage::Lexical: return "lexical word";
    case GrammaticalizationStage::FunctionWord: return "function word";
    case GrammaticalizationStage::Particle: return "particle";
    case GrammaticalizationStage::Clitic: return "clitic";
    case GrammaticalizationStage::Affix: return "affix";
    case GrammaticalizationStage::Fossilized: return "fossilized";
  }
  return "?";
}

const char* grammaticalizationTargetName(GrammaticalizationTarget t) {
  switch (t) {
    case GrammaticalizationTarget::DefiniteArticle: return "definite article";
    case GrammaticalizationTarget::IndefiniteArticle:
      return "indefinite article";
    case GrammaticalizationTarget::FutureMarker: return "future marker";
  }
  return "?";
}

const char* eventTypeName(EventType t) {
  switch (t) {
    case EventType::SoundChange: return "SoundChange";
    case EventType::WordReplacement: return "WordReplacement";
    case EventType::CaseLoss: return "CaseLoss";
    case EventType::CaseCreation: return "CaseCreation";
    case EventType::WordOrderShift: return "WordOrderShift";
    case EventType::Grammaticalization: return "Grammaticalization";
    case EventType::PhonemeCreation: return "PhonemeCreation";
    case EventType::PhonemeLoss: return "PhonemeLoss";
    case EventType::LanguageSplit: return "LanguageSplit";
  }
  return "?";
}

HomophonyAnalysis analyzeHomophony(const CaseSystem& cs) {
  HomophonyAnalysis out;
  out.activeCases = static_cast<int>(cs.cases.size());
  if (cs.cases.size() < 2 || cs.paradigms.empty()) {
    out.avgDistinctForms = out.activeCases;
    return out;
  }

  const std::size_t nPar = cs.paradigms.size();
  // For each ordered case pair (i < j), count paradigms where the endings
  // are identical.
  std::size_t totalDistinct = 0;
  std::map<std::pair<GCase, GCase>, std::size_t> identicalCount;
  for (const Paradigm& p : cs.paradigms) {
    std::vector<PhonemicForm> seen;
    for (GCase c : cs.cases) {
      const PhonemicForm& form = p.endings[static_cast<std::size_t>(c)];
      if (std::find(seen.begin(), seen.end(), form) == seen.end())
        seen.push_back(form);
    }
    totalDistinct += seen.size();
    for (std::size_t i = 0; i < cs.cases.size(); ++i) {
      for (std::size_t j = i + 1; j < cs.cases.size(); ++j) {
        GCase a = cs.cases[i], b = cs.cases[j];
        if (p.endings[static_cast<std::size_t>(a)] ==
            p.endings[static_cast<std::size_t>(b)]) {
          ++identicalCount[{a, b}];
        }
      }
    }
  }
  out.avgDistinctForms =
      static_cast<double>(totalDistinct) / static_cast<double>(nPar);

  for (const auto& [pair, count] : identicalCount) {
    // pair.first < pair.second by construction; the lower enum value is the
    // more core case and wins the merger.
    if (count == nPar) {
      out.fullPairs.emplace_back(pair.second, pair.first);
    } else if (count * 2 >= nPar) {
      out.partialPairs.emplace_back(pair.second, pair.first);
    }
  }
  return out;
}

void mergeCase(CaseSystem& cs, GCase loser, GCase winner) {
  (void)winner;  // the winner keeps its endings; nothing to move
  cs.cases.erase(std::remove(cs.cases.begin(), cs.cases.end(), loser),
                 cs.cases.end());
  for (Paradigm& p : cs.paradigms) {
    p.endings[static_cast<std::size_t>(loser)].clear();
  }
}

bool caseSystemExhausted(const CaseSystem& cs) {
  if (cs.cases.empty()) return false;  // already gone
  if (cs.cases.size() > 1) return false;
  for (const Paradigm& p : cs.paradigms) {
    if (!p.endings[static_cast<std::size_t>(cs.cases[0])].empty())
      return false;
  }
  return true;
}

}  // namespace lang
