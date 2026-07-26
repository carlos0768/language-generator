#include "lang/RuleApply.h"

#include <algorithm>

namespace lang {
namespace {

// Generic stem-final vowel standing in for the (unknown) stem when a rule is
// applied to a bound suffix: open central unrounded /a/-like.
PhonemeId genericStemVowel() {
  Features f;
  f.type = SegType::Vowel;
  f.height = Height::Open;
  f.backness = Backness::Central;
  return encode(f);
}

// Checks env slots against positions walking outward from the target.
// `slots` are listed left-to-right; for the `before` context the last slot is
// adjacent to the target.
bool matchBefore(const PhonemicForm& form, std::size_t target,
                 const std::vector<EnvSlot>& slots) {
  std::ptrdiff_t pos = static_cast<std::ptrdiff_t>(target) - 1;
  for (auto it = slots.rbegin(); it != slots.rend(); ++it) {
    if (it->kind == EnvSlot::Kind::WordBoundary) {
      if (pos != -1) return false;
      // Boundary consumes the edge; nothing may precede it.
      pos = -2;
    } else {
      if (pos < 0) return false;
      if (!it->matcher.matches(form[static_cast<std::size_t>(pos)]))
        return false;
      --pos;
    }
  }
  return true;
}

bool matchAfter(const PhonemicForm& form, std::size_t target,
                const std::vector<EnvSlot>& slots) {
  std::size_t n = form.size();
  std::size_t pos = target + 1;
  for (const EnvSlot& slot : slots) {
    if (slot.kind == EnvSlot::Kind::WordBoundary) {
      if (pos != n) return false;
      pos = n + 1;
    } else {
      if (pos >= n) return false;
      if (!slot.matcher.matches(form[pos])) return false;
      ++pos;
    }
  }
  return true;
}

bool positionOk(const PhonemicForm& form, std::size_t target, PositionReq req,
                bool isSuffix) {
  if (req == PositionReq::Any) return true;
  // NonInitialVowel: at least one vowel precedes the target. A suffix always
  // follows the stem, so every suffix vowel counts as non-initial.
  if (isSuffix) return true;
  for (std::size_t i = 0; i < target; ++i)
    if (isVowel(form[i])) return true;
  return false;
}

}  // namespace

std::vector<std::size_t> matchSites(const PhonemicForm& form,
                                    const SoundChangeRule& rule,
                                    bool isSuffix) {
  // For suffixes, prepend a generic stem vowel so that (a) the left edge is
  // not a word boundary and (b) preceding-vowel contexts (V_V, V_) can match
  // at the suffix's first segment, as they would after a real stem.
  PhonemicForm padded;
  const PhonemicForm* subject = &form;
  std::size_t offset = 0;
  if (isSuffix) {
    padded.reserve(form.size() + 1);
    padded.push_back(genericStemVowel());
    padded.insert(padded.end(), form.begin(), form.end());
    subject = &padded;
    offset = 1;
  }

  std::vector<std::size_t> sites;
  for (std::size_t i = offset; i < subject->size(); ++i) {
    if (!rule.target.matches((*subject)[i])) continue;
    if (!positionOk(*subject, i, rule.position, isSuffix)) continue;
    if (!matchBefore(*subject, i, rule.env.before)) continue;
    if (!matchAfter(*subject, i, rule.env.after)) continue;
    sites.push_back(i - offset);
  }
  return sites;
}

RuleApplication applyRule(const PhonemicForm& form, const SoundChangeRule& rule,
                          bool isSuffix) {
  std::vector<std::size_t> sites = matchSites(form, rule, isSuffix);
  if (sites.empty()) return {form, false};

  PhonemicForm out = form;
  const Transformation& t = rule.transform;

  switch (t.kind) {
    case Transformation::Kind::SetFeatures: {
      for (std::size_t i : sites) {
        out[i] = encode(t.set.apply(decode(out[i])));
      }
      break;
    }
    case Transformation::Kind::DeleteSegment: {
      // Minimal-word constraint: deletion never reduces a free word below two
      // segments (real languages resist eroding words to nothing). Bound
      // suffixes (case endings) MAY erode to zero — that erosion is what
      // drives case merger.
      if (!isSuffix && form.size() <= 2) return {form, false};
      // Right-to-left so indices stay valid.
      for (auto it = sites.rbegin(); it != sites.rend(); ++it) {
        if (!isSuffix && out.size() <= 2) break;
        out.erase(out.begin() + static_cast<std::ptrdiff_t>(*it));
      }
      break;
    }
    case Transformation::Kind::Insert: {
      PhonemeId ins = encode(t.inserted);
      for (auto it = sites.rbegin(); it != sites.rend(); ++it) {
        std::size_t at = t.insertAfter ? *it + 1 : *it;
        out.insert(out.begin() + static_cast<std::ptrdiff_t>(at), ins);
      }
      break;
    }
    case Transformation::Kind::Metathesize: {
      // Swap target with its left neighbor (CVr -> CrV). Overlapping sites
      // are skipped left-to-right so each segment takes part in at most one
      // swap.
      std::ptrdiff_t lastTouched = -10;
      for (std::size_t i : sites) {
        if (i == 0) continue;
        if (static_cast<std::ptrdiff_t>(i) - 1 <= lastTouched) continue;
        std::swap(out[i - 1], out[i]);
        lastTouched = static_cast<std::ptrdiff_t>(i);
      }
      break;
    }
    case Transformation::Kind::CopyFromNeighbor: {
      for (std::size_t i : sites) {
        std::ptrdiff_t ni = t.copyFromLeft ? static_cast<std::ptrdiff_t>(i) - 1
                                           : static_cast<std::ptrdiff_t>(i) + 1;
        if (ni < 0 || ni >= static_cast<std::ptrdiff_t>(form.size())) continue;
        Features neighbor = decode(form[static_cast<std::size_t>(ni)]);
        Features self = decode(out[i]);
        if (t.copyPlace) self.place = neighbor.place;
        if (t.copyManner) self.manner = neighbor.manner;
        if (t.copyVoicing) self.voiced = neighbor.voiced;
        out[i] = encode(self);
      }
      break;
    }
  }

  return {out, out != form};
}

}  // namespace lang
