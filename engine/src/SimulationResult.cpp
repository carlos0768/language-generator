#include "lang/SimulationResult.h"

#include <algorithm>

namespace lang {

const DerivationStep* DerivationTimeline::stepAt(Generation gen) const {
  // Last step with step.gen <= gen.
  auto it = std::upper_bound(
      steps.begin(), steps.end(), gen,
      [](Generation g, const DerivationStep& s) { return g < s.gen; });
  if (it == steps.begin()) return nullptr;
  return &*(it - 1);
}

const DerivationTimeline* LanguageNode::timeline(MeaningId m) const {
  auto it = std::lower_bound(
      wordTimelines.begin(), wordTimelines.end(), m,
      [](const DerivationTimeline& tl, MeaningId mm) { return tl.meaning < mm; });
  if (it != wordTimelines.end() && it->meaning == m) return &*it;
  return nullptr;
}

PhonemicForm SimulationResult::formAt(LanguageId lang, MeaningId meaning,
                                      Generation gen) const {
  const LanguageNode* cur = node(lang);
  while (cur) {
    if (const DerivationTimeline* tl = cur->timeline(meaning)) {
      if (const DerivationStep* step = tl->stepAt(gen)) return step->result;
    }
    if (!cur->parent) break;
    cur = node(*cur->parent);
  }
  return {};
}

const GrammarSnapshot* SimulationResult::grammarSnapshotAt(
    LanguageId lang, Generation gen) const {
  const LanguageNode* cur = node(lang);
  while (cur) {
    const auto& snaps = cur->grammarSnapshots;
    auto it = std::upper_bound(
        snaps.begin(), snaps.end(), gen,
        [](Generation g, const GrammarSnapshot& s) { return g < s.gen; });
    if (it != snaps.begin()) return &*(it - 1);
    if (!cur->parent) break;
    cur = node(*cur->parent);
  }
  return nullptr;
}

const Grammar* SimulationResult::grammarAt(LanguageId lang,
                                           Generation gen) const {
  const GrammarSnapshot* snap = grammarSnapshotAt(lang, gen);
  return snap ? &snap->grammar : nullptr;
}

std::vector<PhonemeId> SimulationResult::inventoryAt(LanguageId lang,
                                                     Generation gen) const {
  const LanguageNode* cur = node(lang);
  while (cur) {
    const auto& deltas = cur->inventoryDeltas;
    auto it = std::upper_bound(
        deltas.begin(), deltas.end(), gen,
        [](Generation g, const InventoryDelta& d) { return g < d.gen; });
    if (it != deltas.begin()) return (it - 1)->inventory;
    if (!cur->parent) break;
    cur = node(*cur->parent);
  }
  return {};
}

std::vector<DerivationStep> SimulationResult::derivationChain(
    LanguageId lang, MeaningId meaning) const {
  // Path from root down to `lang`.
  std::vector<const LanguageNode*> path;
  for (const LanguageNode* cur = node(lang); cur;
       cur = cur->parent ? node(*cur->parent) : nullptr) {
    path.push_back(cur);
  }
  std::reverse(path.begin(), path.end());

  std::vector<DerivationStep> chain;
  for (const LanguageNode* n : path) {
    if (const DerivationTimeline* tl = n->timeline(meaning)) {
      chain.insert(chain.end(), tl->steps.begin(), tl->steps.end());
    }
  }
  return chain;
}

std::vector<LanguageId> SimulationResult::languagesAt(Generation gen) const {
  std::vector<LanguageId> out;
  for (const LanguageNode& n : nodes) {
    bool alive =
        n.birthGen <= gen && (n.isLeaf() ? gen <= n.endGen : gen < n.endGen);
    if (alive) out.push_back(n.id);
  }
  return out;
}

std::vector<EventId> SimulationResult::eventsFor(LanguageId lang) const {
  std::vector<EventId> out;
  for (const LanguageNode* cur = node(lang); cur;
       cur = cur->parent ? node(*cur->parent) : nullptr) {
    out.insert(out.end(), cur->events.begin(), cur->events.end());
  }
  std::sort(out.begin(), out.end(), [this](EventId a, EventId b) {
    if (events[a].generation != events[b].generation)
      return events[a].generation < events[b].generation;
    return a < b;
  });
  return out;
}

}  // namespace lang
