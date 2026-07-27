import Foundation

/// Japanese display strings for the stable English identifiers the bridge
/// returns (event types and rule categories keep English keys so filtering
/// and color mapping never depend on display language).
enum L10n {
    static let eventTypes: [String: String] = [
        "SoundChange": "音変化",
        "WordReplacement": "語彙置換",
        "CaseLoss": "格消失",
        "CaseCreation": "格獲得",
        "WordOrderShift": "語順変化",
        "Grammaticalization": "文法化",
        "PhonemeCreation": "音素獲得",
        "PhonemeLoss": "音素消失",
        "LanguageSplit": "言語分岐",
    ]

    static let ruleCategories: [String: String] = [
        "lenition": "弱化",
        "fortition": "強化",
        "palatalization": "口蓋化",
        "assimilation": "同化",
        "final deletion": "語末削除",
        "vowel raising": "母音上昇",
        "vowel lowering": "母音下降",
        "vowel fronting": "母音前舌化",
        "vowel reduction": "母音弱化",
        "epenthesis": "音挿入",
        "metathesis": "音位転換",
        "nasalization": "鼻音化",
    ]

    /// Stages of the translation pipeline, as returned by the engine.
    static let translationStages: [String: String] = [
        "input": "原文",
        "analysis": "解析",
        "semantics": "意味",
        "target": "対象言語",
        "lexicon": "語彙",
        "loan": "借用",
        "morphology": "形態論",
        "syntax": "統語",
        "output": "出力",
    ]

    static func eventType(_ key: String) -> String {
        eventTypes[key] ?? key
    }

    static func translationStage(_ key: String) -> String {
        translationStages[key] ?? key
    }

    static func ruleCategory(_ key: String) -> String {
        ruleCategories[key] ?? key
    }
}
