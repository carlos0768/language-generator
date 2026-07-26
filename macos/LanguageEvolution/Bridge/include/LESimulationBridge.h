// Objective-C bridge to the C++ language evolution engine.
//
// This header is pure Objective-C (no C++ types) so it can be imported from
// Swift; all C++ lives in LESimulationBridge.mm.

#import <Foundation/Foundation.h>

NS_ASSUME_NONNULL_BEGIN

/// Simulation parameters (mirrors lang::SimulationConfig).
@interface LEConfig : NSObject
@property(nonatomic) uint64_t seed;
@property(nonatomic) uint32_t generations;
@property(nonatomic) double soundChangeRate;
@property(nonatomic) double grammarChangeRate;
@property(nonatomic) double lexicalReplacementRate;
@property(nonatomic) BOOL enableBranching;
@property(nonatomic) double branchingRate;
@property(nonatomic) uint32_t maxLanguages;
/// Bake Japanese descriptions/explanations into the simulation (rule texts,
/// event texts, grammar explanations, case/article/tense names).
@property(nonatomic) BOOL japaneseDescriptions;
@end

/// One vocabulary row: the same meaning at two points in time.
@interface LEWordRow : NSObject
@property(nonatomic) uint32_t meaning;
@property(nonatomic, copy) NSString *gloss;
@property(nonatomic, copy) NSString *formA;
@property(nonatomic, copy) NSString *formB;
@end

/// One step of a word's derivation chain.
@interface LEDerivationStep : NSObject
@property(nonatomic) uint32_t generation;
@property(nonatomic, copy) NSString *form;
/// Human-readable rule/cause; empty for the initial form.
@property(nonatomic, copy) NSString *ruleText;
@end

/// One evolution event (timeline entry).
@interface LEEvent : NSObject
@property(nonatomic) uint32_t eventId;
@property(nonatomic, copy) NSString *typeName;
@property(nonatomic) uint32_t generation;
@property(nonatomic) uint32_t languageId;
@property(nonatomic, copy) NSString *text;
/// Descriptions of the earlier events that caused this one (PRD 23).
@property(nonatomic, copy) NSArray<NSString *> *causes;
@end

/// Grammar state at a point in time.
@interface LEGrammarInfo : NSObject
@property(nonatomic) uint32_t generation;
@property(nonatomic, copy) NSString *wordOrder;
@property(nonatomic) uint32_t caseCount;
@property(nonatomic, copy) NSString *caseNames;
@property(nonatomic, copy) NSString *articles;
@property(nonatomic, copy) NSString *tense;
@property(nonatomic) uint32_t genders;
@property(nonatomic, copy) NSString *explanation;
@end

/// Phoneme inventory at a point in time, with the latest +/- changes.
@interface LEPhonemeInventory : NSObject
@property(nonatomic, copy) NSArray<NSString *> *consonants;
@property(nonatomic, copy) NSArray<NSString *> *vowels;
@property(nonatomic, copy) NSArray<NSString *> *added;
@property(nonatomic, copy) NSArray<NSString *> *removed;
@end

/// Family tree node.
@interface LETreeNode : NSObject
@property(nonatomic) uint32_t languageId;
@property(nonatomic, copy) NSString *name;
@property(nonatomic) uint32_t birthGen;
@property(nonatomic) uint32_t endGen;
@property(nonatomic, copy) NSArray<LETreeNode *> *children;
@end

/// An instantiated sound-change rule.
@interface LERuleInfo : NSObject
@property(nonatomic, copy) NSString *category;
@property(nonatomic, copy) NSString *text;
@property(nonatomic) uint32_t startGen;
@property(nonatomic) uint32_t endGen;
@property(nonatomic) double initialAdoption;
@property(nonatomic) double spreadRate;
@property(nonatomic) double maxAdoption;
@end

/// Owns one simulation result and answers all UI queries against it.
/// Queries are backed by the in-memory C++ result (binary searches over
/// sparse histories), so timeline scrubbing needs no re-parsing.
@interface LESimulationBridge : NSObject

/// Runs a simulation of the bundled Proto-X demo language.
- (BOOL)runDemoWithConfig:(LEConfig *)config NS_SWIFT_NAME(runDemo(config:));

/// Runs a simulation of one of the bundled source languages:
/// 0 = Proto-X, 1 = Japanese, 2 = English.
- (BOOL)runBuiltinSource:(uint32_t)source
                  config:(LEConfig *)config
    NS_SWIFT_NAME(runBuiltin(_:config:));

/// Runs a simulation of a language loaded from engine JSON.
- (BOOL)runWithSourceJSON:(NSString *)json
                   config:(LEConfig *)config NS_SWIFT_NAME(run(sourceJSON:config:));

/// Loads a previously saved project.
- (BOOL)loadProjectJSON:(NSString *)json NS_SWIFT_NAME(loadProject(json:));

/// Serializes the current project (returns nil if nothing was run).
- (nullable NSString *)saveProjectJSON;

@property(nonatomic, readonly) BOOL hasResult;
@property(nonatomic, readonly) uint32_t generations;

- (nullable LETreeNode *)familyTree;
- (NSArray<NSNumber *> *)allLanguageIds;
- (NSArray<NSNumber *> *)languagesAtGeneration:(uint32_t)gen
    NS_SWIFT_NAME(languages(at:));
- (NSString *)languageName:(uint32_t)languageId NS_SWIFT_NAME(languageName(_:));

- (NSArray<LEWordRow *> *)wordsForLanguage:(uint32_t)languageId
                               generationA:(uint32_t)a
                               generationB:(uint32_t)b
    NS_SWIFT_NAME(words(language:generationA:generationB:));

- (NSArray<LEDerivationStep *> *)derivationForMeaning:(uint32_t)meaning
                                             language:(uint32_t)languageId
    NS_SWIFT_NAME(derivation(meaning:language:));

- (nullable LEGrammarInfo *)grammarAtGeneration:(uint32_t)gen
                                       language:(uint32_t)languageId
    NS_SWIFT_NAME(grammar(at:language:));

- (NSArray<LEGrammarInfo *> *)grammarTimelineForLanguage:(uint32_t)languageId
                                            upToGeneration:(uint32_t)gen
    NS_SWIFT_NAME(grammarTimeline(language:upTo:));

- (nullable LEPhonemeInventory *)phonemesAtGeneration:(uint32_t)gen
                                             language:(uint32_t)languageId
    NS_SWIFT_NAME(phonemes(at:language:));

- (NSArray<LEEvent *> *)eventsForLanguage:(uint32_t)languageId
                           upToGeneration:(uint32_t)gen
    NS_SWIFT_NAME(events(language:upTo:));

- (NSArray<LERuleInfo *> *)rulesForLanguage:(uint32_t)languageId
    NS_SWIFT_NAME(rules(language:));

@end

NS_ASSUME_NONNULL_END
