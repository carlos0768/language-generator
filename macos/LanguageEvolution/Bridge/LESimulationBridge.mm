#import "LESimulationBridge.h"

#include <memory>
#include <string>
#include <vector>

#include "lang/EvolutionEngine.h"
#include "lang/GrammarCoupling.h"
#include "lang/Phonemes.h"
#include "lang/ProtoX.h"
#include "lang/SampleLanguages.h"
#include "lang/Serialization.h"
#include "lang/Translation.h"

using namespace lang;

@implementation LEConfig
- (instancetype)init {
  if ((self = [super init])) {
    SimulationConfig defaults;
    _seed = defaults.seed;
    _generations = defaults.generations;
    _soundChangeRate = defaults.soundChangeRate;
    _grammarChangeRate = defaults.grammarChangeRate;
    _lexicalReplacementRate = defaults.lexicalReplacementRate;
    _enableBranching = defaults.enableBranching;
    _branchingRate = defaults.branchingRate;
    _maxLanguages = defaults.maxLanguages;
    _japaneseDescriptions = YES;
  }
  return self;
}
@end

@implementation LEWordRow
@end
@implementation LEDerivationStep
@end
@implementation LEEvent
@end
@implementation LEGrammarInfo
@end
@implementation LEPhonemeInventory
@end
@implementation LETreeNode
@end
@implementation LERuleInfo
@end
@implementation LETranslationStep
@end
@implementation LETranslationResult
@end
@implementation LEConcept
@end

namespace {

NSString *str(const std::string &s) {
  return [NSString stringWithUTF8String:s.c_str()];
}

SimulationConfig toCpp(LEConfig *config) {
  SimulationConfig cfg;
  cfg.seed = config.seed;
  cfg.generations = config.generations;
  cfg.soundChangeRate = config.soundChangeRate;
  cfg.grammarChangeRate = config.grammarChangeRate;
  cfg.lexicalReplacementRate = config.lexicalReplacementRate;
  cfg.enableBranching = config.enableBranching;
  cfg.branchingRate = config.branchingRate;
  cfg.maxLanguages = config.maxLanguages;
  cfg.descLanguage =
      config.japaneseDescriptions ? DescLang::Japanese : DescLang::English;
  return cfg;
}

LEGrammarInfo *grammarInfo(const Grammar &g, Generation gen,
                           const std::string &explanation, DescLang lang) {
  LEGrammarInfo *info = [[LEGrammarInfo alloc] init];
  info.generation = gen;
  info.wordOrder = str(wordOrderName(g.wordOrder));
  info.caseCount = static_cast<uint32_t>(g.caseSystem.cases.size());
  const char *separator = lang == DescLang::Japanese ? "\u30fb" : ", ";
  std::string names;
  for (std::size_t i = 0; i < g.caseSystem.cases.size(); ++i) {
    if (i) names += separator;
    names += caseName(g.caseSystem.cases[i], lang);
  }
  info.caseNames = str(names);
  info.articles = str(articleSystemName(g.articleSystem, lang));
  info.tense = str(tenseSystemName(g.tenseSystem, lang));
  info.genders = g.grammaticalGenders;
  info.explanation = str(explanation);
  return info;
}

}  // namespace

#pragma mark - Translation

namespace {

const char *wordClassKey(WordClass wc) {
  switch (wc) {
    case WordClass::Noun: return "noun";
    case WordClass::Verb: return "verb";
    case WordClass::Adjective: return "adjective";
    case WordClass::Adverb: return "adverb";
    case WordClass::Pronoun: return "pronoun";
    case WordClass::Determiner: return "determiner";
    case WordClass::Adposition: return "adposition";
    case WordClass::Numeral: return "numeral";
    case WordClass::Conjunction: return "conjunction";
    case WordClass::Particle: return "particle";
    case WordClass::Other: return "other";
  }
  return "other";
}

LETranslationResult *wrap(const TranslationResult &r) {
  LETranslationResult *out = [[LETranslationResult alloc] init];
  out.ok = r.ok ? YES : NO;
  out.errorText = str(r.error);
  out.outputText = str(r.outputText);
  out.outputIPA = str(r.outputIPA);
  out.interlinear = str(r.interlinear);
  out.meaningText = str(r.meaningText);
  out.semanticsJSON = str(r.ok ? clauseToJson(r.semantics) : std::string());
  out.confidence = r.confidence;

  NSMutableArray<LETranslationStep *> *steps = [NSMutableArray array];
  for (const TranslationStep &s : r.steps) {
    LETranslationStep *step = [[LETranslationStep alloc] init];
    step.stage = str(s.stage);
    step.detail = str(s.detail);
    [steps addObject:step];
  }
  out.steps = steps;

  NSMutableArray<NSString *> *warnings = [NSMutableArray array];
  for (const std::string &w : r.warnings) [warnings addObject:str(w)];
  out.warnings = warnings;
  return out;
}

LETranslationResult *failure(NSString *message) {
  LETranslationResult *out = [[LETranslationResult alloc] init];
  out.ok = NO;
  out.errorText = message;
  out.outputText = @"";
  out.outputIPA = @"";
  out.interlinear = @"";
  out.meaningText = @"";
  out.semanticsJSON = @"";
  out.steps = @[];
  out.warnings = @[];
  return out;
}

}  // namespace


@implementation LESimulationBridge {
  std::unique_ptr<SimulationResult> _result;  // freed by ARC via dealloc
}

- (BOOL)runDemoWithConfig:(LEConfig *)config {
  return [self runBuiltinSource:0 config:config];
}

- (BOOL)runBuiltinSource:(uint32_t)source config:(LEConfig *)config {
  Language lang;
  switch (source) {
    case 1: lang = buildJapanese(); break;
    case 2: lang = buildEnglish(); break;
    default: lang = buildProtoX(); break;
  }
  EvolutionEngine engine;
  _result = std::make_unique<SimulationResult>(
      engine.simulate(lang, toCpp(config)));
  return YES;
}

- (BOOL)runWithSourceJSON:(NSString *)json config:(LEConfig *)config {
  auto source = languageFromJson(json.UTF8String);
  if (!source) return NO;
  EvolutionEngine engine;
  _result = std::make_unique<SimulationResult>(
      engine.simulate(*source, toCpp(config)));
  return YES;
}

- (BOOL)loadProjectJSON:(NSString *)json {
  auto loaded = projectFromJson(json.UTF8String);
  if (!loaded) return NO;
  _result = std::make_unique<SimulationResult>(std::move(*loaded));
  return YES;
}

- (NSString *)saveProjectJSON {
  if (!_result) return nil;
  return str(projectToJson(*_result));
}

- (BOOL)hasResult {
  return _result != nullptr;
}

- (uint32_t)generations {
  return _result ? _result->config.generations : 0;
}

- (LETreeNode *)treeNodeFor:(LanguageId)langId {
  const LanguageNode *n = _result->node(langId);
  if (!n) return nil;
  LETreeNode *node = [[LETreeNode alloc] init];
  node.languageId = n->id;
  node.name = str(n->name);
  node.birthGen = n->birthGen;
  node.endGen = n->endGen;
  NSMutableArray<LETreeNode *> *children = [NSMutableArray array];
  for (LanguageId c : n->children) {
    LETreeNode *child = [self treeNodeFor:c];
    if (child) [children addObject:child];
  }
  node.children = children;
  return node;
}

- (LETreeNode *)familyTree {
  if (!_result || _result->nodes.empty()) return nil;
  return [self treeNodeFor:0];
}

- (NSArray<NSNumber *> *)allLanguageIds {
  NSMutableArray<NSNumber *> *out = [NSMutableArray array];
  if (_result) {
    for (const LanguageNode &n : _result->nodes)
      [out addObject:@(n.id)];
  }
  return out;
}

- (NSArray<NSNumber *> *)languagesAtGeneration:(uint32_t)gen {
  NSMutableArray<NSNumber *> *out = [NSMutableArray array];
  if (_result) {
    for (LanguageId id : _result->languagesAt(gen)) [out addObject:@(id)];
  }
  return out;
}

- (NSString *)languageName:(uint32_t)languageId {
  if (_result) {
    if (const LanguageNode *n = _result->node(languageId)) return str(n->name);
  }
  return @"?";
}

- (NSArray<LEWordRow *> *)wordsForLanguage:(uint32_t)languageId
                               generationA:(uint32_t)a
                               generationB:(uint32_t)b {
  NSMutableArray<LEWordRow *> *rows = [NSMutableArray array];
  if (!_result) return rows;
  for (const LexicalEntry &e : _result->source.lexicon.entries()) {
    LEWordRow *row = [[LEWordRow alloc] init];
    row.meaning = e.meaning;
    row.gloss = str(e.gloss);
    row.formA = str(formToString(_result->formAt(languageId, e.meaning, a)));
    row.formB = str(formToString(_result->formAt(languageId, e.meaning, b)));
    [rows addObject:row];
  }
  return rows;
}

- (NSArray<LEDerivationStep *> *)derivationForMeaning:(uint32_t)meaning
                                             language:(uint32_t)languageId {
  NSMutableArray<LEDerivationStep *> *steps = [NSMutableArray array];
  if (!_result) return steps;
  for (const DerivationStep &s :
       _result->derivationChain(languageId, meaning)) {
    LEDerivationStep *step = [[LEDerivationStep alloc] init];
    step.generation = s.gen;
    step.form = str(formToString(s.result));
    if (s.rule != kNoRule && s.rule < _result->rules.size()) {
      step.ruleText = str(_result->rules[s.rule].description);
    } else {
      bool isSeed = s.note == "initial form" || s.note == "\u521d\u671f\u5f62";
      step.ruleText = str(isSeed ? "" : s.note);
    }
    [steps addObject:step];
  }
  return steps;
}

- (LEGrammarInfo *)grammarAtGeneration:(uint32_t)gen
                              language:(uint32_t)languageId {
  if (!_result) return nil;
  const GrammarSnapshot *snap = _result->grammarSnapshotAt(languageId, gen);
  if (!snap) return nil;
  return grammarInfo(snap->grammar, snap->gen, snap->explanation,
                     _result->config.descLanguage);
}

- (NSArray<LEGrammarInfo *> *)grammarTimelineForLanguage:(uint32_t)languageId
                                          upToGeneration:(uint32_t)gen {
  NSMutableArray<LEGrammarInfo *> *out = [NSMutableArray array];
  if (!_result) return out;
  // Snapshots along the root -> language path, oldest first.
  std::vector<const LanguageNode *> path;
  for (const LanguageNode *cur = _result->node(languageId); cur;
       cur = cur->parent ? _result->node(*cur->parent) : nullptr) {
    path.push_back(cur);
  }
  for (auto it = path.rbegin(); it != path.rend(); ++it) {
    for (const GrammarSnapshot &s : (*it)->grammarSnapshots) {
      if (s.gen > gen) break;
      [out addObject:grammarInfo(s.grammar, s.gen, s.explanation,
                                 _result->config.descLanguage)];
    }
  }
  return out;
}

- (LEPhonemeInventory *)phonemesAtGeneration:(uint32_t)gen
                                    language:(uint32_t)languageId {
  if (!_result) return nil;
  LEPhonemeInventory *inv = [[LEPhonemeInventory alloc] init];
  NSMutableArray<NSString *> *consonants = [NSMutableArray array];
  NSMutableArray<NSString *> *vowels = [NSMutableArray array];
  for (PhonemeId id : _result->inventoryAt(languageId, gen)) {
    NSString *sym = str(ipaSymbol(id));
    [(isVowel(id) ? vowels : consonants) addObject:sym];
  }
  inv.consonants = consonants;
  inv.vowels = vowels;

  // Latest +/- delta at or before `gen` along the parent chain (PRD 24).
  NSMutableArray<NSString *> *added = [NSMutableArray array];
  NSMutableArray<NSString *> *removed = [NSMutableArray array];
  const LanguageNode *cur = _result->node(languageId);
  const InventoryDelta *latest = nullptr;
  while (cur && !latest) {
    for (const InventoryDelta &d : cur->inventoryDeltas) {
      if (d.gen <= gen && (!latest || d.gen >= latest->gen)) latest = &d;
    }
    cur = cur->parent ? _result->node(*cur->parent) : nullptr;
  }
  if (latest) {
    for (PhonemeId id : latest->added) [added addObject:str(ipaSymbol(id))];
    for (PhonemeId id : latest->removed)
      [removed addObject:str(ipaSymbol(id))];
  }
  inv.added = added;
  inv.removed = removed;
  return inv;
}

- (NSArray<LEEvent *> *)eventsForLanguage:(uint32_t)languageId
                           upToGeneration:(uint32_t)gen {
  NSMutableArray<LEEvent *> *out = [NSMutableArray array];
  if (!_result) return out;
  for (EventId id : _result->eventsFor(languageId)) {
    const EvolutionEvent &e = _result->events[id];
    if (e.generation > gen) continue;
    LEEvent *event = [[LEEvent alloc] init];
    event.eventId = e.id;
    event.typeName = str(eventTypeName(e.type));
    event.generation = e.generation;
    event.languageId = e.language;
    event.text = str(e.description);
    NSMutableArray<NSString *> *causes = [NSMutableArray array];
    for (EventId c : e.causes) {
      if (c < _result->events.size())
        [causes addObject:str(_result->events[c].description)];
    }
    event.causes = causes;
    [out addObject:event];
  }
  return out;
}

- (NSArray<LERuleInfo *> *)rulesForLanguage:(uint32_t)languageId {
  NSMutableArray<LERuleInfo *> *out = [NSMutableArray array];
  if (!_result) return out;
  // Rules referenced by this language's (and ancestors') sound-change events.
  for (EventId id : _result->eventsFor(languageId)) {
    const EvolutionEvent &e = _result->events[id];
    if (e.rule == kNoRule || e.rule >= _result->rules.size()) continue;
    const SoundChangeRule &r = _result->rules[e.rule];
    LERuleInfo *info = [[LERuleInfo alloc] init];
    info.category = str(categoryName(r.category));
    info.text = str(r.description);
    info.startGen = r.startGen;
    info.endGen = r.endGen;
    info.initialAdoption = r.diffusion.initialAdoption;
    info.spreadRate = r.diffusion.spreadRate;
    info.maxAdoption = r.diffusion.maxAdoption;
    [out addObject:info];
  }
  return out;
}

- (LETranslationResult *)translateText:(NSString *)text
                        sourceLanguage:(uint32_t)sourceLanguage
                      sourceGeneration:(uint32_t)sourceGeneration
                        targetLanguage:(uint32_t)targetLanguage
                      targetGeneration:(uint32_t)targetGeneration {
  if (!_result) return failure(@"no simulation has been run");
  TranslationEngine translator(*_result);
  TranslationResult r = translator.translate(
      LanguageStateId{sourceLanguage, sourceGeneration},
      LanguageStateId{targetLanguage, targetGeneration},
      std::string(text.UTF8String ?: ""));
  return wrap(r);
}

- (LETranslationResult *)analyzeText:(NSString *)text
                            language:(uint32_t)languageId
                          generation:(uint32_t)generation {
  if (!_result) return failure(@"no simulation has been run");
  TranslationEngine translator(*_result);
  TranslationResult r = translator.analyze(LanguageStateId{languageId, generation},
                                           std::string(text.UTF8String ?: ""));
  return wrap(r);
}

- (LETranslationResult *)realizeSemanticsJSON:(NSString *)json
                                     language:(uint32_t)languageId
                                   generation:(uint32_t)generation {
  if (!_result) return failure(@"no simulation has been run");
  SemanticClause clause;
  std::string error;
  if (!clauseFromJson(std::string(json.UTF8String ?: ""), clause, error))
    return failure(str(error));
  TranslationEngine translator(*_result);
  return wrap(translator.realize(clause, LanguageStateId{languageId, generation}));
}

- (NSArray<LEConcept *> *)conceptsForLanguage:(uint32_t)languageId
                                   generation:(uint32_t)generation {
  NSMutableArray<LEConcept *> *out = [NSMutableArray array];
  if (!_result) return out;
  TranslationEngine translator(*_result);
  for (const auto &c :
       translator.conceptInventory(LanguageStateId{languageId, generation})) {
    LEConcept *info = [[LEConcept alloc] init];
    info.conceptId = c.id;
    info.gloss = str(c.gloss);
    info.wordClass = @(wordClassKey(c.wordClass));
    [out addObject:info];
  }
  return out;
}

@end
