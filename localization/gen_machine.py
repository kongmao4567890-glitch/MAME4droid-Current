#!/usr/bin/env python3
"""Fill machine_lines.txt and machine_words.txt with an offline translation model.

usage: gen_machine.py <list of cheat texts, one per line with \\n escapes>
                      <list of input texts> <model folder> [words]

Only what the dictionaries cannot handle goes through the model: sentences, and
words that no entry of terms.txt covers.  A result is dropped, and the rule
based text used, when a number, a negation or an on/off does not come through.

The model is OPUS-MT English-Chinese (Helsinki-NLP, CC-BY 4.0) in the packaging
of Argos Translate; needs the ctranslate2 and sentencepiece modules.
"""
import collections
import os
import re
import sys

import ctranslate2
import sentencepiece

import translate

HERE = os.path.dirname(os.path.abspath(__file__))
NOTICE = '# 由 gen_machine.py 用离线模型 OPUS-MT en-zh (Helsinki-NLP, CC-BY 4.0) 生成，请勿手工修改。\n' \
         '# 需要更正的条目请写进 lines.txt / terms.txt，它们优先于本文件。\n'

FIXES = [('作弊者', '金手指'), ('作弊码', '金手指'), ('作弊代码', '金手指'), ('作弊', '金手指'), ('骗子', '金手指'), ('骗局', '金手指'), ('性格', '角色'), ('激活密钥', '激活键'), ('字元', '角色'), ('信用额度', '币数'), ('图形化', '图像'), ('欺骗', '金手指'),
         ('老板', '首领'), ('字符', '角色'), ('人物', '角色'), ('荧幕', '画面'), ('屏幕', '画面'), ('健康', '体力'),
         ('项目', '道具'), ('物品', '道具'), ('舞台', '关卡'), ('敌方', '敌人'), ('播放者', '玩家'),
         ('播放器', '玩家'), ('玩者', '玩家'), ('存盘', '保存'), ('信用额', '币数'), ('学分', '币数'), ('信贷', '币数'), ('按键键', '按键')]
SENTENCE = re.compile(r"\b(?:you|your|you'll|will|is|are|was|be|the|this|that|it|its|it's|if|when|to|so|because|don't|can|can't|"
                      r"must|should|may|have|has|does|do|not|and|or|but|there|then|while|until|after|before)\b", re.I)


class Model:
    def __init__(self, folder):
        self.words = sentencepiece.SentencePieceProcessor(os.path.join(folder, 'sentencepiece.model'))
        self.model = ctranslate2.Translator(os.path.join(folder, 'model'), device='cpu', compute_type='int8',
                                            inter_threads=max(1, (os.cpu_count() or 2) - 1), intra_threads=1)

    def __call__(self, texts):
        res = self.model.translate_batch([self.words.encode(t, out_type=str) for t in texts], beam_size=4,
                                         max_batch_size=2048, batch_type='tokens', replace_unknowns=True,
                                         repetition_penalty=1.1, no_repeat_ngram_size=5)
        return [''.join(r.hypotheses[0]).replace('\u2581', ' ').strip() for r in res]


# what the model makes of names it does not know
RUDE = re.compile('鸡巴|阴道|阴茎|屁股|妓|婊|狗屎|他妈|操|性交|强奸|乳|厌食|避孕|自慰|妈的|淫|睾|精液|肛|同性恋')

def is_sentence(text):
    words = re.findall(r"[A-Za-z']{2,}", text)
    return len(words) >= 7 and len(SENTENCE.findall(text)) >= 2


def faithful(en, zh):
    if not translate.HAN.search(zh) or len(zh) > len(en) * 1.2 + 6 or len(zh) * 6 < len(en):
        return False
    if sorted(re.findall(r'\d+', en)) != sorted(re.findall(r'\d+', zh)):
        return False
    negated = re.search(r"\b(?:not|no|never|none|cannot|without|nothing|un\w+able)\b|n't\b", en, re.I)
    if bool(negated) != bool(re.search('[不没無无未别勿非莫禁]|免', zh)):
        return False
    if re.search(r'\boff\b', en, re.I) and not re.search('关|掉|停|离', zh.replace('关卡', '')):
        return False
    if re.search(r'\b(?:on|enabled?|activated?)\b', en, re.I) and re.search('关闭|禁用', zh) and not re.search(r'\b(?:off|disabled?|closed?)\b', en, re.I):
        return False
    if re.search('装入|装载', zh) is None and re.search(r'\bload', en, re.I) and re.search('装货|负载', zh):
        return False
    new = {w.lower() for w in re.findall('[A-Za-z]{2,}', zh)} - set(re.findall('[a-z]+', en.lower()))
    if new - {'hp', 'mp', 'ok', 'cpu', 'ko', 'on', 'off'} or RUDE.search(zh):  # made up words
        return False
    if re.search('[\ue000-\uf8ff\ufffd]', zh):  # broken characters
        return False
    if re.search(r'(.{2,})\1\1', zh) or '语Name' in zh or '\ufffd' in zh:
        return False
    # names of buttons and codes have to survive
    return all(w in zh for w in re.findall(r'\b[A-Z]{1,2}\d\b|\b0x[0-9A-Fa-f]+\b', en))


def polish(zh):
    for a, b in FIXES:
        zh = zh.replace(a, b)
    zh = re.sub(r'(?<=[\u3400-\u9fff）”])\s*,\s*', '，', zh)
    zh = re.sub(r'(?<=[\u3400-\u9fff）”])\s*\.(?=\s|$)', '。', zh)
    zh = re.sub(r'(?<=[\u3400-\u9fff])\s*!', '！', zh)
    zh = re.sub(r'(?<=[\u3400-\u9fff])\s*\?', '？', zh)
    zh = re.sub(r'(?<=[\u3400-\u9fff])\s*:', '：', zh)
    zh = re.sub(r'\(([^()]*[\u3400-\u9fff][^()]*)\)', r'（\1）', zh)
    return translate.tidy(zh)


def escape(s):
    return s.replace('\\', '\\\\').replace('\n', '\\n')


def main(cheats, inputs, folder, only=None):
    model = Model(folder)
    translate.MACHINE_LINES.clear()
    translate.MACHINE_WORDS.clear()
    lines, words = set(), collections.Counter()
    for path, terms in ((cheats, None), (inputs, 'terms_input.txt')):
        translate.use(terms)
        for text in open(path, encoding='utf-8'):
            for line in text.rstrip('\n').split('\\n'):
                line = line.strip()
                if line in translate.LINES or not re.search('[A-Za-z]{3}', line):
                    continue
                if is_sentence(line):
                    lines.add(line)
                    continue
                zh = translate.label(line)
                for w in set(translate.leftovers(zh if zh is not None else line)):
                    if translate._spell(w) is None:
                        words[w.lower()] += 1

    todo = sorted(lines) if only != 'words' else []
    good = 0
    with open(os.path.join(HERE, 'machine_lines.txt' if todo else os.devnull), 'w', encoding='utf-8') as out:
        out.write(NOTICE)
        for en, zh in zip(todo, model(todo)):
            zh = polish(zh)
            if faithful(en, zh):
                out.write('%s => %s\n' % (escape(en), escape(zh)))
                good += 1
    print('sentences: %d of %d' % (good, len(todo)), file=sys.stderr)

    todo = sorted(w for w in words if re.fullmatch(r"[a-z][a-z'\-]{2,}[a-z]", w))
    good = 0
    # on its own a word is easily misread, so ask in several ways and take what most agree on
    ways = ['%s', 'the %s', 'The %s.', 'This is %s.', 'I have a %s']
    asked = [way % (w if '%s' != way else w.capitalize()) for way in ways for w in todo]
    answers = model(asked)
    with open(os.path.join(HERE, 'machine_words.txt'), 'w', encoding='utf-8') as out:
        out.write(NOTICE)
        for i, en in enumerate(todo):
            votes = collections.Counter()
            for n in range(len(ways)):
                zh = re.sub(r'\s*[(（].*', '', polish(answers[n * len(todo) + i])).rstrip('。.!！ ')
                zh = zh if en.endswith("'s") else re.sub('(?<=..)的$', '', zh)
                zh = re.sub('^(?:这是|这个|那个|我有|该|这|那)(?:一|个|只|把|张|台|件|条|辆|支|座|位|种|块|本|名|艘|架|匹|根|颗|套|座)*', '', zh)
                if re.fullmatch(r'[\u3400-\u9fff·]{1,7}', zh):
                    votes[zh] += 1
            if not votes:
                continue
            zh, count = votes.most_common(1)[0]
            if count >= 4 and len(zh) <= len(en) and not RUDE.search(zh) and not re.search(r'(.+)\1', zh):
                out.write('%s => %s\n' % (en, zh))
                good += 1
    print('words: %d of %d' % (good, len(todo)), file=sys.stderr)


if __name__ == '__main__':
    main(*sys.argv[1:])
