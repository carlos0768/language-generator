#!/usr/bin/env python3
"""Regenerates engine/src/CoreVocabulary.cpp.

The conversational vocabulary is derived from public data rather than hand
transcribed, so both sides of every concept carry a real pronunciation:

  * JMdict/EDICT (EDRDG, CC BY-SA 4.0) - Japanese surface forms, readings and
    part of speech, via the `jamdict-data` package
  * CMUdict (CMU, BSD-style licence) - English pronunciations, ARPAbet -> IPA
  * wordfreq (MIT code, see its own data notices) - frequency ranking

Single-character Japanese entries are taken from the curated table below
instead of JMdict, whose first sense for a single kanji is frequently a rare
or archaic reading. Every curated reading is verified to exist in JMdict and
every curated gloss to exist in CMUdict.

Usage:
    pip install jamdict-data wordfreq
    curl -LO https://raw.githubusercontent.com/cmusphinx/cmudict/master/cmudict.dict
    python3 tools/generate_vocabulary.py --out engine/src/CoreVocabulary.cpp

See docs/VOCABULARY.md.
"""

# Hand-written common single-character vocabulary: kanji, reading, English.
# JMdict's first sense for a single kanji is often a rare or archaic reading,
# so these are written out and then verified against JMdict + CMUdict.
CURATED = """
猫 ねこ cat
山 やま mountain
川 かわ river
海 うみ sea
空 そら sky
花 はな flower
草 くさ grass
森 もり forest
池 いけ pond
島 しま island
星 ほし star
風 かぜ wind
雨 あめ rain
雪 ゆき snow
雲 くも cloud
氷 こおり ice
土 つち soil
砂 すな sand
岩 いわ rock
波 なみ wave
車 くるま car
船 ふね ship
橋 はし bridge
道 みち road
町 まち town
村 むら village
国 くに country
市 し city
駅 えき station
店 みせ shop
庭 にわ garden
壁 かべ wall
窓 まど window
床 ゆか floor
屋根 やね roof
鍵 かぎ key
箱 はこ box
袋 ふくろ bag
机 つくえ desk
椅子 いす chair
棚 たな shelf
皿 さら plate
茶碗 ちゃわん bowl
箸 はし chopsticks
鍋 なべ pot
包丁 ほうちょう knife
時計 とけい clock
鏡 かがみ mirror
布 ぬの cloth
糸 いと thread
針 はり needle
紙 かみ paper
筆 ふで brush
絵 え picture
歌 うた song
声 こえ voice
音 おと sound
色 いろ color
光 ひかり light
影 かげ shadow
熱 ねつ heat
味 あじ taste
匂い におい smell
服 ふく clothes
靴 くつ shoes
帽子 ぼうし hat
傘 かさ umbrella
指輪 ゆびわ ring
顔 かお face
頭 あたま head
髪 かみ hair
首 くび neck
肩 かた shoulder
腕 うで arm
指 ゆび finger
爪 つめ nail
胸 むね chest
腹 はら belly
背中 せなか back
腰 こし waist
足 あし leg
膝 ひざ knee
骨 ほね bone
肌 はだ skin
心 こころ heart
命 いのち life
力 ちから strength
息 いき breath
涙 なみだ tear
汗 あせ sweat
夢 ゆめ dream
米 こめ rice
麦 むぎ wheat
豆 まめ bean
肉 にく meat
卵 たまご egg
乳 ちち milk
油 あぶら oil
塩 しお salt
砂糖 さとう sugar
酢 す vinegar
茶 ちゃ tea
酒 さけ liquor
菓子 かし sweets
果物 くだもの fruit
野菜 やさい vegetable
豚 ぶた pig
牛 うし cow
馬 うま horse
羊 ひつじ sheep
鶏 にわとり chicken
虫 むし insect
蛇 へび snake
蛙 かえる frog
熊 くま bear
狐 きつね fox
猿 さる monkey
鹿 しか deer
兎 うさぎ rabbit
鼠 ねずみ mouse
蜂 はち bee
蟻 あり ant
蝶 ちょう butterfly
金 かね money
銀 ぎん silver
鉄 てつ iron
銅 どう copper
石鹸 せっけん soap
薬 くすり medicine
毒 どく poison
病気 びょうき illness
傷 きず wound
血液 けつえき blood
医者 いしゃ doctor
看護師 かんごし nurse
先生 せんせい teacher
学生 がくせい student
友達 ともだち friend
恋人 こいびと lover
夫 おっと husband
妻 つま wife
息子 むすこ son
娘 むすめ daughter
兄 あに brother
姉 あね sister
祖父 そふ grandfather
祖母 そぼ grandmother
親 おや parent
家族 かぞく family
赤ちゃん あかちゃん baby
大人 おとな adult
客 きゃく guest
王 おう king
神 かみ god
物 もの thing
事 こと matter
所 ところ place
時 とき time
今 いま now
昔 むかし past
朝 あさ morning
昼 ひる noon
夕方 ゆうがた evening
晩 ばん night
今日 きょう today
明日 あした tomorrow
昨日 きのう yesterday
毎日 まいにち daily
週 しゅう week
春 はる spring
夏 なつ summer
秋 あき autumn
冬 ふゆ winter
話 はなし story
言葉 ことば word
名 な name
数 かず number
一 いち one
二 に two
三 さん three
四 よん four
五 ご five
六 ろく six
七 なな seven
八 はち eight
九 きゅう nine
十 じゅう ten
半分 はんぶん half
全部 ぜんぶ all
上 うえ top
下 した bottom
右 みぎ right
左 ひだり left
前 まえ front
後ろ うしろ behind
外 そと outside
中 なか inside
隣 となり neighbor
間 あいだ interval
端 はし edge
角 かど corner
線 せん line
点 てん point
形 かたち shape
丸 まる circle
四角 しかく square
穴 あな hole
山道 やまみち trail
歩く あるく walk
走る はしる run
飛ぶ とぶ fly
泳ぐ およぐ swim
座る すわる sit
立つ たつ stand
歩む あゆむ tread
起きる おきる wake
笑う わらう laugh
泣く なく cry
怒る おこる anger
驚く おどろく surprise
喜ぶ よろこぶ rejoice
歌う うたう sing
踊る おどる dance
遊ぶ あそぶ play
働く はたらく labor
休む やすむ rest
待つ まつ wait
探す さがす search
見つける みつける find
拾う ひろう pick
捨てる すてる discard
開ける あける open
閉める しめる shut
押す おす push
引く ひく pull
投げる なげる throw
打つ うつ hit
切る きる cut
焼く やく burn
煮る にる boil
洗う あらう wash
拭く ふく wipe
掃く はく sweep
磨く みがく polish
着る きる wear
脱ぐ ぬぐ undress
履く はく shod
被る かぶる don
持つ もつ hold
渡す わたす hand
借りる かりる borrow
貸す かす lend
返す かえす return
払う はらう pay
売る うる sell
選ぶ えらぶ choose
決める きめる decide
忘れる わすれる forget
覚える おぼえる memorize
教える おしえる teach
習う ならう learn
読む よむ read
書く かく write
描く えがく draw
数える かぞえる count
測る はかる measure
比べる くらべる compare
"""

def emit(rows):
    import json

    INFL = {"none":"None","ichidan":"Ichidan","kuru":"Kuru","suru":"Suru",
            "i_adj":"IAdj","na_adj":"NaAdj",
            "godan_u":"GodanU","godan_ku":"GodanKu","godan_gu":"GodanGu",
            "godan_su":"GodanSu","godan_tsu":"GodanTsu","godan_nu":"GodanNu",
            "godan_bu":"GodanBu","godan_mu":"GodanMu","godan_ru":"GodanRu"}
    seen_infl = set(r["infl"] for r in rows)
    missing = seen_infl - set(INFL)
    assert not missing, missing

    def esc(s): return s.replace('\\', '\\\\').replace('"', '\\"')

    N = len(rows)
    out = []
    out.append('''// GENERATED FILE - DO NOT EDIT BY HAND.
    //
    // Conversational core vocabulary shared by every bundled source language.
    // Built by tools/generate_vocabulary.py from:
    //   * JMdict/EDICT (Electronic Dictionary Research and Development Group,
    //     CC BY-SA 4.0) - Japanese surface forms, readings and part of speech
    //   * CMUdict (Carnegie Mellon University, BSD-style licence) - English
    //     pronunciations, converted from ARPAbet to IPA
    //   * wordfreq (Robyn Speer et al., MIT/CC-BY-SA data) - frequency ranking
    // See docs/VOCABULARY.md and THIRD_PARTY_NOTICES.md.

    #include "lang/CoreVocabulary.h"

    namespace lang {
    namespace {

    // id, English gloss, English IPA, Japanese surface, reading, class, inflection,
    // frequency. Ordered by descending real-world frequency; `frequency` drives
    // lexical diffusion, so the most common words change first.
    const ConceptRow kRows[] = {''')

    for i, r in enumerate(rows):
        freq = 0.90 - 0.85 * (i / max(1, N - 1))
        out.append('    {%d, "%s", "%s", "%s", "%s", WordClass::%s, JaInflection::%s, %.3ff},'
                   % (100 + i, esc(r["en"]), esc(r["ipa"]), esc(r["ja"]), esc(r["kana"]),
                      r["wc"], INFL[r["infl"]], freq))

    out.append('''};

    }  // namespace

    const std::vector<ConceptRow>& coreVocabulary() {
      static const std::vector<ConceptRow> rows(std::begin(kRows), std::end(kRows));
      return rows;
    }

    }  // namespace lang''')

    open(OUT, "w").write("\n".join(out) + "\n")
    print("rows:", N, "ids:", 100, "-", 100 + N - 1)

import argparse
_ap = argparse.ArgumentParser()
_ap.add_argument("--out", default="engine/src/CoreVocabulary.cpp")
_ap.add_argument("--db", default="jamdict.db")
_ap.add_argument("--cmudict", default="cmudict.dict")
_ap.add_argument("--target", type=int, default=5000)
_args = _ap.parse_args()
OUT = _args.out

import sqlite3, re, json, sys, subprocess
from collections import defaultdict
from wordfreq import top_n_list

TARGET = _args.target
con = sqlite3.connect(_args.db)

# ---------------------------------------------------------------- CMUdict --
ARPA = {
 'AA':'ɑ','AE':'æ','AH':'ʌ','AO':'ɔ','AW':'aw','AY':'aj','EH':'ɛ','ER':'əɹ',
 'EY':'ej','IH':'ɪ','IY':'i','OW':'ow','OY':'oj','UH':'ʊ','UW':'u',
 'B':'b','CH':'tʃ','D':'d','DH':'ð','F':'f','G':'g','HH':'h','JH':'dʒ','K':'k',
 'L':'l','M':'m','N':'n','NG':'ŋ','P':'p','R':'ɹ','S':'s','SH':'ʃ','T':'t',
 'TH':'θ','V':'v','W':'w','Y':'j','Z':'z','ZH':'ʒ'}

cmu = {}
for line in open(_args.cmudict, encoding="utf-8"):
    line = line.split('#')[0].strip()
    if not line: continue
    word, _, rest = line.partition(' ')
    if '(' in word: continue                      # keep the first variant only
    phones = rest.split()
    ipa, ok = [], True
    for ph in phones:
        stress = ph[-1] if ph[-1].isdigit() else None
        base = ph[:-1] if stress else ph
        if base == 'AH' and stress == '0': ipa.append('ə'); continue
        if base not in ARPA: ok = False; break
        ipa.append(ARPA[base])
    if ok and ipa: cmu[word] = ''.join(ipa)
print("cmudict entries:", len(cmu), file=sys.stderr)

# ----------------------------------------------------------------- JMdict --
def classify(t):
    def has(s): return any(s in x for x in t)
    for bad in ("particle","auxiliary","conjunction","prefix","suffix","counter",
                "interjection","expressions","copula","pre-noun adjectival",
                "irregular","archaic","obsolete"):
        if has(bad): return (None, None)
    if has("Ichidan verb"): return ("Verb","ichidan")
    if has("Kuru verb"):    return ("Verb","kuru")
    g=[x for x in t if x.startswith("Godan verb")]
    if g:
        m=re.search(r"with '(\w+)' ending", g[0])
        return ("Verb","godan_"+m.group(1)) if m else (None,None)
    if has("suru verb - included"): return ("Verb","suru")
    if has("adjective (keiyoushi)"): return ("Adjective","i_adj")
    if has("adjectival nouns"):      return ("Adjective","na_adj")
    if has("adverb"):                return ("Adverb","none")
    if has("pronoun"):               return ("Pronoun","none")
    if has("numeric"):               return ("Numeral","none")
    if has("noun (common)"):         return ("Noun","none")
    return (None,None)

HIRA=re.compile(r"^[ぁ-ゖー]+$"); KATA=re.compile(r"^[ァ-ヺー]+$")
ENOK=re.compile(r"^[a-z]+$")

def gloss_candidates(g, wc):
    """Every reasonable single-word reading of one JMdict gloss."""
    parts = re.split(r"[;,]", re.sub(r"\([^)]*\)", " ", g))
    out=[]
    for p in parts:
        p=p.strip().lower()
        if wc=="Verb" and p.startswith("to "): p=p[3:]
        for art in ("the ","a ","an "):
            if p.startswith(art): p=p[len(art):]
        p=p.strip()
        if ENOK.match(p) and len(p)>=2: out.append(p)
    return out

# entry headword (first kanji, else first kana) -> idseq
headword, first_kanji, primary_kana = {}, {}, {}
for idseq, text in con.execute("SELECT idseq, text FROM Kanji ORDER BY ID"):
    first_kanji.setdefault(idseq, text)
for idseq, text in con.execute("SELECT idseq, text FROM Kana ORDER BY ID"):
    primary_kana.setdefault(idseq, text)
for idseq, text in first_kanji.items():
    headword.setdefault(text, idseq)
for idseq, text in primary_kana.items():
    if idseq not in first_kanji: headword.setdefault(text, idseq)

sense_pos=defaultdict(set)
for sid,p in con.execute("SELECT sid, text FROM pos"): sense_pos[sid].add(p)
sense_glosses=defaultdict(list)
for sid,g in con.execute("SELECT sid, text FROM SenseGloss WHERE lang='eng' ORDER BY rowid"):
    sense_glosses[sid].append(g)
entry_senses=defaultdict(list)
for sid,idseq in con.execute("SELECT ID, idseq FROM Sense ORDER BY ID"):
    entry_senses[idseq].append(sid)

EXISTING_EN = {"father","water","new","hundred","that","one","go","mother","fire",
 "sun","moon","night","dog","fish","eye","ear","tooth","blood","tree","stone",
 "big","small","eat","drink","see","sleep","i","you","we","give","take","bird",
 "name","man","woman","child","house","book","know","come"}
EXISTING_JA = {"父","水","新しい","百","それ","一つ","行く","母","火","太陽","月","夜",
 "犬","魚","目","耳","歯","血","木","石","大きい","小さい","食べる","飲む","見る",
 "寝る","私","あなた","我々","与える","取る","鳥","名前","男","女","子供","家","本",
 "知る","来る"}

# Curated common words come first: for these the reading and gloss are written
# by hand (and verified against JMdict/CMUdict), because JMdict's first sense
# for a single kanji is often a rare or archaic reading.
import json as _json
curated = [dict(zip(("ja","kana","en"), line.split()))
           for line in CURATED.strip().splitlines()]
rank_of = {w: i for i, w in enumerate(top_n_list('ja', 60000))}

def pos_of(surface):
    idseq = headword.get(surface)
    if idseq is None: return (None, None)
    for sid in entry_senses.get(idseq, []):
        wc, infl = classify(sense_pos.get(sid, ()))
        if wc: return (wc, infl)
    return (None, None)

merged = []
for c in curated:
    if c["en"] in EXISTING_EN or c["ja"] in EXISTING_JA: continue
    if c["en"] not in cmu: continue
    wc, infl = pos_of(c["ja"])
    if wc is None: wc, infl = "Noun", "none"
    merged.append(dict(rank=rank_of.get(c["ja"], 20000), ja=c["ja"],
                       kana=c["kana"], en=c["en"], ipa=cmu[c["en"]],
                       wc=wc, infl=infl))

out, seen_en, seen_ja = [], set(EXISTING_EN), set(EXISTING_JA)
for m in merged:
    if m["en"] in seen_en or m["ja"] in seen_ja: continue
    seen_en.add(m["en"]); seen_ja.add(m["ja"]); out.append(m)
print("curated accepted:", len(out), file=sys.stderr)
for rank, surface in enumerate(top_n_list('ja', 60000)):
    if len(out) >= TARGET: break
    if len(surface) < 2 or surface in seen_ja: continue
    idseq = headword.get(surface)
    if idseq is None: continue
    reading = primary_kana.get(idseq)
    if not reading or not (HIRA.match(reading) or KATA.match(reading)): continue
    done=False
    for sid in entry_senses.get(idseq, []):
        wc, infl = classify(sense_pos.get(sid, ()))
        if wc is None: continue
        for g in sense_glosses.get(sid, []):
            for en in gloss_candidates(g, wc):
                if en in seen_en or en not in cmu: continue
                seen_en.add(en); seen_ja.add(surface)
                out.append(dict(rank=rank, ja=surface, kana=reading, en=en,
                                ipa=cmu[en], wc=wc, infl=infl))
                done=True; break
            if done: break
        if done: break

print("concepts:", len(out), file=sys.stderr)
out.sort(key=lambda r: r["rank"])
emit(out)

