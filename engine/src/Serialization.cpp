#include "lang/Serialization.h"

#include <nlohmann/json.hpp>

#include "lang/Phonemes.h"

namespace lang {
namespace {

using nlohmann::json;

json toJson(const PhonemicForm& f) {
  json a = json::array();
  for (PhonemeId id : f) a.push_back(id);
  return a;
}

PhonemicForm formFromJson(const json& j) {
  PhonemicForm f;
  for (const auto& v : j) f.push_back(v.get<PhonemeId>());
  return f;
}

json toJson(const LexicalEntry& e) {
  return json{{"meaning", e.meaning},
              {"gloss", e.gloss},
              {"form", toJson(e.form)},
              {"display", formToString(e.form)},
              {"wordClass", static_cast<int>(e.wordClass)},
              {"frequency", e.frequency},
              {"declensionClass", e.declensionClass},
              {"gender", e.gender}};
}

LexicalEntry entryFromJson(const json& j) {
  LexicalEntry e;
  e.meaning = j.at("meaning").get<MeaningId>();
  e.gloss = j.at("gloss").get<std::string>();
  e.form = formFromJson(j.at("form"));
  e.wordClass = static_cast<WordClass>(j.at("wordClass").get<int>());
  e.frequency = j.at("frequency").get<float>();
  e.declensionClass = j.at("declensionClass").get<std::uint16_t>();
  e.gender = j.at("gender").get<std::uint8_t>();
  return e;
}

json toJson(const CaseSystem& cs) {
  json cases = json::array();
  for (GCase c : cs.cases) cases.push_back(static_cast<int>(c));
  json paradigms = json::array();
  for (const Paradigm& p : cs.paradigms) {
    json endings = json::array();
    for (const PhonemicForm& f : p.endings) endings.push_back(toJson(f));
    paradigms.push_back(
        json{{"declensionClass", p.declensionClass}, {"endings", endings}});
  }
  return json{{"cases", cases}, {"paradigms", paradigms}};
}

CaseSystem caseSystemFromJson(const json& j) {
  CaseSystem cs;
  for (const auto& c : j.at("cases"))
    cs.cases.push_back(static_cast<GCase>(c.get<int>()));
  for (const auto& pj : j.at("paradigms")) {
    Paradigm p;
    p.declensionClass = pj.at("declensionClass").get<std::uint16_t>();
    const auto& endings = pj.at("endings");
    for (std::size_t i = 0; i < kMaxCases && i < endings.size(); ++i) {
      p.endings[i] = formFromJson(endings[i]);
    }
    cs.paradigms.push_back(std::move(p));
  }
  return cs;
}

json toJson(const Grammar& g) {
  return json{{"wordOrder", static_cast<int>(g.wordOrder)},
              {"caseSystem", toJson(g.caseSystem)},
              {"tenseSystem", static_cast<int>(g.tenseSystem)},
              {"articleSystem", static_cast<int>(g.articleSystem)},
              {"grammaticalGenders", g.grammaticalGenders},
              {"subjectAgreement", g.subjectAgreement},
              {"objectAgreement", g.objectAgreement}};
}

Grammar grammarFromJson(const json& j) {
  Grammar g;
  g.wordOrder = static_cast<WordOrder>(j.at("wordOrder").get<int>());
  g.caseSystem = caseSystemFromJson(j.at("caseSystem"));
  g.tenseSystem = static_cast<TenseSystem>(j.at("tenseSystem").get<int>());
  g.articleSystem =
      static_cast<ArticleSystem>(j.at("articleSystem").get<int>());
  g.grammaticalGenders = j.at("grammaticalGenders").get<std::uint8_t>();
  g.subjectAgreement = j.at("subjectAgreement").get<bool>();
  g.objectAgreement = j.at("objectAgreement").get<bool>();
  return g;
}

json toJson(const GrammaticalizationChain& c) {
  return json{{"source", c.source},
              {"target", static_cast<int>(c.target)},
              {"stage", static_cast<int>(c.stage)},
              {"lastAdvancedGen", c.lastAdvancedGen}};
}

GrammaticalizationChain chainFromJson(const json& j) {
  GrammaticalizationChain c;
  c.source = j.at("source").get<MeaningId>();
  c.target =
      static_cast<GrammaticalizationTarget>(j.at("target").get<int>());
  c.stage = static_cast<GrammaticalizationStage>(j.at("stage").get<int>());
  c.lastAdvancedGen = j.at("lastAdvancedGen").get<Generation>();
  return c;
}

json toJson(const Language& l) {
  json entries = json::array();
  for (const LexicalEntry& e : l.lexicon.entries()) entries.push_back(toJson(e));
  json chains = json::array();
  for (const auto& c : l.chains) chains.push_back(toJson(c));
  return json{{"id", l.id},
              {"name", l.name},
              {"grammar", toJson(l.grammar)},
              {"lexicon", entries},
              {"chains", chains},
              {"birthGen", l.birthGen}};
}

Language languageFromJsonObj(const json& j) {
  Language l;
  l.id = j.at("id").get<LanguageId>();
  l.name = j.at("name").get<std::string>();
  l.grammar = grammarFromJson(j.at("grammar"));
  for (const auto& e : j.at("lexicon")) l.lexicon.add(entryFromJson(e));
  if (j.contains("chains"))
    for (const auto& c : j.at("chains")) l.chains.push_back(chainFromJson(c));
  l.birthGen = j.value("birthGen", 0u);
  return l;
}

json toJson(const SimulationConfig& c) {
  json cats = json::array();
  for (bool b : c.categoryEnabled) cats.push_back(b);
  return json{{"seed", c.seed},
              {"generations", c.generations},
              {"soundChangeRate", c.soundChangeRate},
              {"grammarChangeRate", c.grammarChangeRate},
              {"lexicalReplacementRate", c.lexicalReplacementRate},
              {"enableBranching", c.enableBranching},
              {"branchingRate", c.branchingRate},
              {"maxLanguages", c.maxLanguages},
              {"descLanguage", static_cast<int>(c.descLanguage)},
              {"categoryEnabled", cats}};
}

SimulationConfig configFromJson(const json& j) {
  SimulationConfig c;
  c.seed = j.at("seed").get<std::uint64_t>();
  c.generations = j.at("generations").get<std::uint32_t>();
  c.soundChangeRate = j.at("soundChangeRate").get<double>();
  c.grammarChangeRate = j.at("grammarChangeRate").get<double>();
  c.lexicalReplacementRate = j.at("lexicalReplacementRate").get<double>();
  c.enableBranching = j.at("enableBranching").get<bool>();
  c.branchingRate = j.at("branchingRate").get<double>();
  c.maxLanguages = j.at("maxLanguages").get<std::uint32_t>();
  c.descLanguage = static_cast<DescLang>(j.value("descLanguage", 0));
  if (j.contains("categoryEnabled")) {
    const auto& cats = j.at("categoryEnabled");
    for (std::size_t i = 0; i < kNumCategories && i < cats.size(); ++i)
      c.categoryEnabled[i] = cats[i].get<bool>();
  }
  return c;
}

json matcherToJson(const FeatureMatcher& m) {
  json j = json::object();
  if (m.type) j["type"] = static_cast<int>(*m.type);
  if (m.place) j["place"] = static_cast<int>(*m.place);
  if (m.manner) j["manner"] = static_cast<int>(*m.manner);
  if (m.voiced) j["voiced"] = *m.voiced;
  if (m.aspirated) j["aspirated"] = *m.aspirated;
  if (m.nasal) j["nasal"] = *m.nasal;
  if (m.height) j["height"] = static_cast<int>(*m.height);
  if (m.backness) j["backness"] = static_cast<int>(*m.backness);
  if (m.rounded) j["rounded"] = *m.rounded;
  if (m.isLong) j["isLong"] = *m.isLong;
  return j;
}

FeatureMatcher matcherFromJson(const json& j) {
  FeatureMatcher m;
  if (j.contains("type")) m.type = static_cast<SegType>(j["type"].get<int>());
  if (j.contains("place")) m.place = static_cast<Place>(j["place"].get<int>());
  if (j.contains("manner"))
    m.manner = static_cast<Manner>(j["manner"].get<int>());
  if (j.contains("voiced")) m.voiced = j["voiced"].get<bool>();
  if (j.contains("aspirated")) m.aspirated = j["aspirated"].get<bool>();
  if (j.contains("nasal")) m.nasal = j["nasal"].get<bool>();
  if (j.contains("height"))
    m.height = static_cast<Height>(j["height"].get<int>());
  if (j.contains("backness"))
    m.backness = static_cast<Backness>(j["backness"].get<int>());
  if (j.contains("rounded")) m.rounded = j["rounded"].get<bool>();
  if (j.contains("isLong")) m.isLong = j["isLong"].get<bool>();
  return m;
}

json deltaToJson(const FeatureDelta& d) {
  json j = json::object();
  if (d.type) j["type"] = static_cast<int>(*d.type);
  if (d.place) j["place"] = static_cast<int>(*d.place);
  if (d.manner) j["manner"] = static_cast<int>(*d.manner);
  if (d.voiced) j["voiced"] = *d.voiced;
  if (d.aspirated) j["aspirated"] = *d.aspirated;
  if (d.nasal) j["nasal"] = *d.nasal;
  if (d.height) j["height"] = static_cast<int>(*d.height);
  if (d.backness) j["backness"] = static_cast<int>(*d.backness);
  if (d.rounded) j["rounded"] = *d.rounded;
  if (d.isLong) j["isLong"] = *d.isLong;
  return j;
}

FeatureDelta featureDeltaFromJson(const json& j) {
  FeatureDelta d;
  if (j.contains("type")) d.type = static_cast<SegType>(j["type"].get<int>());
  if (j.contains("place")) d.place = static_cast<Place>(j["place"].get<int>());
  if (j.contains("manner"))
    d.manner = static_cast<Manner>(j["manner"].get<int>());
  if (j.contains("voiced")) d.voiced = j["voiced"].get<bool>();
  if (j.contains("aspirated")) d.aspirated = j["aspirated"].get<bool>();
  if (j.contains("nasal")) d.nasal = j["nasal"].get<bool>();
  if (j.contains("height"))
    d.height = static_cast<Height>(j["height"].get<int>());
  if (j.contains("backness"))
    d.backness = static_cast<Backness>(j["backness"].get<int>());
  if (j.contains("rounded")) d.rounded = j["rounded"].get<bool>();
  if (j.contains("isLong")) d.isLong = j["isLong"].get<bool>();
  return d;
}

json envToJson(const Environment& e) {
  auto slots = [](const std::vector<EnvSlot>& v) {
    json a = json::array();
    for (const EnvSlot& s : v) {
      a.push_back(json{{"kind", static_cast<int>(s.kind)},
                       {"matcher", matcherToJson(s.matcher)}});
    }
    return a;
  };
  return json{{"before", slots(e.before)}, {"after", slots(e.after)}};
}

Environment envFromJson(const json& j) {
  auto slots = [](const json& a) {
    std::vector<EnvSlot> v;
    for (const auto& sj : a) {
      EnvSlot s;
      s.kind = static_cast<EnvSlot::Kind>(sj.at("kind").get<int>());
      s.matcher = matcherFromJson(sj.at("matcher"));
      v.push_back(std::move(s));
    }
    return v;
  };
  Environment e;
  e.before = slots(j.at("before"));
  e.after = slots(j.at("after"));
  return e;
}

json featuresToJson(const Features& f) {
  return json{{"type", static_cast<int>(f.type)},
              {"place", static_cast<int>(f.place)},
              {"manner", static_cast<int>(f.manner)},
              {"voiced", f.voiced},
              {"aspirated", f.aspirated},
              {"nasal", f.nasal},
              {"height", static_cast<int>(f.height)},
              {"backness", static_cast<int>(f.backness)},
              {"rounded", f.rounded},
              {"isLong", f.isLong}};
}

Features featuresFromJson(const json& j) {
  Features f;
  f.type = static_cast<SegType>(j.at("type").get<int>());
  f.place = static_cast<Place>(j.at("place").get<int>());
  f.manner = static_cast<Manner>(j.at("manner").get<int>());
  f.voiced = j.at("voiced").get<bool>();
  f.aspirated = j.at("aspirated").get<bool>();
  f.nasal = j.at("nasal").get<bool>();
  f.height = static_cast<Height>(j.at("height").get<int>());
  f.backness = static_cast<Backness>(j.at("backness").get<int>());
  f.rounded = j.at("rounded").get<bool>();
  f.isLong = j.at("isLong").get<bool>();
  return f;
}

json toJson(const SoundChangeRule& r) {
  return json{{"id", r.id},
              {"category", static_cast<int>(r.category)},
              {"target", matcherToJson(r.target)},
              {"env", envToJson(r.env)},
              {"position", static_cast<int>(r.position)},
              {"transform",
               json{{"kind", static_cast<int>(r.transform.kind)},
                    {"set", deltaToJson(r.transform.set)},
                    {"inserted", featuresToJson(r.transform.inserted)},
                    {"insertAfter", r.transform.insertAfter},
                    {"copyFromLeft", r.transform.copyFromLeft},
                    {"copyPlace", r.transform.copyPlace},
                    {"copyManner", r.transform.copyManner},
                    {"copyVoicing", r.transform.copyVoicing}}},
              {"probability", r.probability},
              {"diffusion",
               json{{"initialAdoption", r.diffusion.initialAdoption},
                    {"spreadRate", r.diffusion.spreadRate},
                    {"maxAdoption", r.diffusion.maxAdoption}}},
              {"startGen", r.startGen},
              {"endGen", r.endGen},
              {"description", r.description}};
}

SoundChangeRule ruleFromJson(const json& j) {
  SoundChangeRule r;
  r.id = j.at("id").get<RuleId>();
  r.category = static_cast<SCCategory>(j.at("category").get<int>());
  r.target = matcherFromJson(j.at("target"));
  r.env = envFromJson(j.at("env"));
  r.position = static_cast<PositionReq>(j.at("position").get<int>());
  const json& t = j.at("transform");
  r.transform.kind =
      static_cast<Transformation::Kind>(t.at("kind").get<int>());
  r.transform.set = featureDeltaFromJson(t.at("set"));
  r.transform.inserted = featuresFromJson(t.at("inserted"));
  r.transform.insertAfter = t.at("insertAfter").get<bool>();
  r.transform.copyFromLeft = t.at("copyFromLeft").get<bool>();
  r.transform.copyPlace = t.at("copyPlace").get<bool>();
  r.transform.copyManner = t.at("copyManner").get<bool>();
  r.transform.copyVoicing = t.at("copyVoicing").get<bool>();
  r.probability = j.at("probability").get<float>();
  const json& d = j.at("diffusion");
  r.diffusion.initialAdoption = d.at("initialAdoption").get<float>();
  r.diffusion.spreadRate = d.at("spreadRate").get<float>();
  r.diffusion.maxAdoption = d.at("maxAdoption").get<float>();
  r.startGen = j.at("startGen").get<Generation>();
  r.endGen = j.at("endGen").get<Generation>();
  r.description = j.at("description").get<std::string>();
  return r;
}

json toJson(const EvolutionEvent& e) {
  json causes = json::array();
  for (EventId c : e.causes) causes.push_back(c);
  return json{{"id", e.id},
              {"type", static_cast<int>(e.type)},
              {"generation", e.generation},
              {"language", e.language},
              {"rule", e.rule},
              {"causes", causes},
              {"description", e.description}};
}

EvolutionEvent eventFromJson(const json& j) {
  EvolutionEvent e;
  e.id = j.at("id").get<EventId>();
  e.type = static_cast<EventType>(j.at("type").get<int>());
  e.generation = j.at("generation").get<Generation>();
  e.language = j.at("language").get<LanguageId>();
  e.rule = j.at("rule").get<RuleId>();
  for (const auto& c : j.at("causes")) e.causes.push_back(c.get<EventId>());
  e.description = j.at("description").get<std::string>();
  return e;
}

json toJson(const LanguageNode& n) {
  json timelines = json::array();
  for (const DerivationTimeline& tl : n.wordTimelines) {
    json steps = json::array();
    for (const DerivationStep& s : tl.steps) {
      steps.push_back(json{{"gen", s.gen},
                           {"rule", s.rule},
                           {"result", toJson(s.result)},
                           {"note", s.note}});
    }
    timelines.push_back(json{{"meaning", tl.meaning}, {"steps", steps}});
  }
  json snaps = json::array();
  for (const GrammarSnapshot& s : n.grammarSnapshots) {
    snaps.push_back(json{{"gen", s.gen},
                         {"grammar", toJson(s.grammar)},
                         {"explanation", s.explanation}});
  }
  json deltas = json::array();
  for (const InventoryDelta& d : n.inventoryDeltas) {
    deltas.push_back(json{{"gen", d.gen},
                          {"added", toJson(d.added)},
                          {"removed", toJson(d.removed)},
                          {"inventory", toJson(d.inventory)}});
  }
  json events = json::array();
  for (EventId e : n.events) events.push_back(e);
  json children = json::array();
  for (LanguageId c : n.children) children.push_back(c);

  json j{{"id", n.id},
         {"name", n.name},
         {"birthGen", n.birthGen},
         {"endGen", n.endGen},
         {"children", children},
         {"wordTimelines", timelines},
         {"grammarSnapshots", snaps},
         {"inventoryDeltas", deltas},
         {"events", events},
         {"finalState", toJson(n.finalState)}};
  if (n.parent) j["parent"] = *n.parent;
  return j;
}

LanguageNode nodeFromJson(const json& j) {
  LanguageNode n;
  n.id = j.at("id").get<LanguageId>();
  n.name = j.at("name").get<std::string>();
  if (j.contains("parent")) n.parent = j.at("parent").get<LanguageId>();
  n.birthGen = j.at("birthGen").get<Generation>();
  n.endGen = j.at("endGen").get<Generation>();
  for (const auto& c : j.at("children"))
    n.children.push_back(c.get<LanguageId>());
  for (const auto& tj : j.at("wordTimelines")) {
    DerivationTimeline tl;
    tl.meaning = tj.at("meaning").get<MeaningId>();
    for (const auto& sj : tj.at("steps")) {
      DerivationStep s;
      s.gen = sj.at("gen").get<Generation>();
      s.rule = sj.at("rule").get<RuleId>();
      s.result = formFromJson(sj.at("result"));
      s.note = sj.at("note").get<std::string>();
      tl.steps.push_back(std::move(s));
    }
    n.wordTimelines.push_back(std::move(tl));
  }
  for (const auto& sj : j.at("grammarSnapshots")) {
    GrammarSnapshot s;
    s.gen = sj.at("gen").get<Generation>();
    s.grammar = grammarFromJson(sj.at("grammar"));
    s.explanation = sj.at("explanation").get<std::string>();
    n.grammarSnapshots.push_back(std::move(s));
  }
  for (const auto& dj : j.at("inventoryDeltas")) {
    InventoryDelta d;
    d.gen = dj.at("gen").get<Generation>();
    d.added = formFromJson(dj.at("added"));
    d.removed = formFromJson(dj.at("removed"));
    d.inventory = formFromJson(dj.at("inventory"));
    n.inventoryDeltas.push_back(std::move(d));
  }
  for (const auto& e : j.at("events")) n.events.push_back(e.get<EventId>());
  n.finalState = languageFromJsonObj(j.at("finalState"));
  return n;
}

}  // namespace

std::string languageToJson(const Language& lang, bool pretty) {
  json j = toJson(lang);
  return pretty ? j.dump(2) : j.dump();
}

std::optional<Language> languageFromJson(const std::string& text) {
  json j = json::parse(text, nullptr, false);
  if (j.is_discarded()) return std::nullopt;
  try {
    return languageFromJsonObj(j);
  } catch (const json::exception&) {
    return std::nullopt;
  }
}

std::string projectToJson(const SimulationResult& result, bool pretty) {
  json nodes = json::array();
  for (const LanguageNode& n : result.nodes) nodes.push_back(toJson(n));
  json rules = json::array();
  for (const SoundChangeRule& r : result.rules) rules.push_back(toJson(r));
  json events = json::array();
  for (const EvolutionEvent& e : result.events) events.push_back(toJson(e));

  json j{{"formatVersion", 1},
         {"config", toJson(result.config)},
         {"source", toJson(result.source)},
         {"nodes", nodes},
         {"rules", rules},
         {"events", events}};
  return pretty ? j.dump(2) : j.dump();
}

std::optional<SimulationResult> projectFromJson(const std::string& text) {
  json j = json::parse(text, nullptr, false);
  if (j.is_discarded()) return std::nullopt;
  try {
    SimulationResult r;
    r.config = configFromJson(j.at("config"));
    r.source = languageFromJsonObj(j.at("source"));
    for (const auto& nj : j.at("nodes")) r.nodes.push_back(nodeFromJson(nj));
    for (const auto& rj : j.at("rules")) r.rules.push_back(ruleFromJson(rj));
    for (const auto& ej : j.at("events")) r.events.push_back(eventFromJson(ej));
    return r;
  } catch (const json::exception&) {
    return std::nullopt;
  }
}

bool resultsIdentical(const SimulationResult& a, const SimulationResult& b) {
  return projectToJson(a, false) == projectToJson(b, false);
}

}  // namespace lang
