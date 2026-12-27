"""Turn the short English labels of cheats, DIP switches and inputs into Chinese.

label(text) gives the translation, or None when nothing useful came out of it.
The words come from terms.txt, whole lines from lines.txt; the grammar is the
list of patterns below, each of which translates its own captured pieces.
"""
import functools
import os
import re

HERE = os.path.dirname(os.path.abspath(__file__))
HAN = re.compile('[\u3400-\u9fff]')


def _load_terms(name):
    terms, names, in_names = {}, set(), False
    for line in open(os.path.join(HERE, name), encoding='utf-8'):
        line = line.rstrip('\n')
        if line.startswith('#'):
            in_names = '角色' in line and '常见' in line
            continue
        for entry in line.split('|'):
            en, sep, zh = entry.partition('=')
            if sep:
                terms[en.lower()] = zh
                if in_names:
                    names.add(en.lower())
    return terms, names


def _load_lines(name):
    lines = {}
    path = os.path.join(HERE, name)
    if not os.path.exists(path):
        return lines
    for line in open(path, encoding='utf-8'):
        en, sep, zh = line.rstrip('\n').partition(' => ')
        if sep and not line.startswith('#'):
            lines[en.replace('\\n', '\n')] = zh.replace('\\n', '\n')
    return lines


COMMON, NAMES = _load_terms('terms.txt')
TERMS = dict(COMMON)
LINES = _load_lines('lines.txt')
LEARNED = {}
MACHINE_LINES = _load_lines('machine_lines.txt')
MACHINE_WORDS = _load_lines('machine_words.txt')
LONGEST = max(len(k.split()) for k in TERMS)

# counters for numbered things: (word, with "Start on", on its own)
STAGES = {'level': '第%s关', 'stage': '第%s关', 'round': '第%s回合', 'world': '第%s世界', 'area': '第%s区域',
          'scene': '第%s场景', 'mission': '任务%s', 'act': '第%s幕', 'wave': '第%s波', 'floor': '第%s层', 'chapter': '第%s章',
          'map': '地图%s', 'zone': '第%s区域', 'course': '第%s赛道', 'race': '第%s场', 'track': '第%s赛道', 'day': '第%s天',
          'section': '第%s区段', 'part': '第%s部分', 'phase': '第%s阶段', 'loop': '第%s周目', 'episode': '第%s章', 'lap': '第%s圈',
          'level select': '第%s关', 'fl.': '第%s层', 'sector': '第%s区段', 'match': '第%s场', 'quest': '任务%s', 'game': '第%s局'}
COUNTS = {'lives': '%s条命', 'life': '%s条命', 'live': '%s条命', 'credits': '%s币', 'credit': '%s币', 'continues': '%s次续关',
          'continue': '%s次续关', 'coins': '%s枚硬币', 'coin': '%s枚硬币', 'bombs': '%s颗炸弹', 'bomb': '%s颗炸弹', 'points': '%s点',
          'pts': '%s分', 'pts.': '%s分', 'seconds': '%s秒', 'secs': '%s秒', 'sec': '%s秒', 'second': '%s秒', 'minutes': '%s分钟',
          'minute': '%s分钟', 'mins': '%s分钟', 'min': '%s分钟', 'hours': '%s小时', 'times': '%s次', 'time': '%s次', 'hits': '%s次命中',
          'hit': '%s次命中', 'players': '%s人', 'player': '%s人', 'keys': '%s把钥匙', 'key': '%s把钥匙', 'stars': '%s颗星',
          'balls': '%s球', 'ball': '%s球', 'rounds': '%s回合', 'wins': '%s胜', 'win': '%s胜', 'years': '%s年', 'days': '%s天',
          'hp': '%s HP', 'mp': '%s MP', 'way': '%s方向', 'ways': '%s方向', 'laps': '%s圈', 'x': '%s倍', 'reels': '%s卷轴',
          'lines': '%s行', 'buttons': '%s按钮', 'games': '%s局', 'races': '%s场', 'gold': '%s金币', 'months': '%s个月', 'cards': '%s张牌',
          'joysticks': '%s摇杆', 'strikes': '%s好球', 'bits': '%s位', 'bit': '%s位'}
NUM = r'(?:[x×]?\d[\d,.]*(?:st|nd|rd|th)?|N)'

# a quoted part of a label, not an apostrophe
QUOTED = re.compile(r"(?<![A-Za-z0-9'])'([^']*(?:[A-Za-z]'[a-z][^']*)?)'(?![A-Za-z0-9'])")
TOKEN = re.compile(r"\s+|%p|[A-Za-z0-9][A-Za-z0-9'\-.&*/]*(?:[A-Za-z0-9.*]|(?<=[sS])')|[A-Za-z0-9]|[^\sA-Za-z0-9]")


def _spell(word):
    """the term for one word, also trying its singular"""
    w = word.lower()
    if w in TERMS:
        return TERMS[w]
    for end, sub in (("'s", ''), ("s'", 's'), ('ies', 'y'), ('es', ''), ('s', '')):
        if w.endswith(end) and len(w) > len(end) + 2 and w[:len(w) - len(end)] + sub in TERMS:
            return TERMS[w[:len(w) - len(end)] + sub] + ('的' if end == "'s" else '')
    if w.endswith('.') and len(w) > 3:
        return _spell(w[:-1])
    m = re.fullmatch(r'([a-z]{3,})(\d[\d\-]*|0x[0-9a-f]+)', w)      # Key1-0, Unknown0400
    if m and m[1] in TERMS:
        return TERMS[m[1]] + m[2]
    m = re.fullmatch(r'(\d+(?:\.\d+)?)([a-z]{3,})', w)                          # 25sec
    if m and m[2] in TERMS:
        return m[1] + TERMS[m[2]]
    if '-' in w:
        parts = [_spell(p) or (p.upper() if len(p) == 1 or p.isdigit() else None) for p in w.split('-') if p]
        if parts and all(p is not None for p in parts) and HAN.search(''.join(parts)):
            return ''.join(parts)
    return None


def _glossary(text):
    """word by word in the original order, longest terms first"""
    words = TOKEN.findall(text)
    solid = [i for i, w in enumerate(words) if not w.isspace()]
    out, i = [], 0                      # (text, kind) with kind zh / raw / name
    while i < len(solid):
        for n in range(min(LONGEST, len(solid) - i), 0, -1):
            chunk = ''.join(words[solid[i]:solid[i + n - 1] + 1])
            low = re.sub(r'\s+', ' ', chunk.lower())
            zh = TERMS.get(low) if n > 1 else _spell(chunk)
            if n == 1 and chunk == 'A' and (i == len(solid) - 1 or not re.match('[A-Za-z]', words[solid[i + 1]])):
                zh = None
            if zh is None and n > 1:
                continue
            if zh is None:
                zh = MACHINE_WORDS.get(low)
            if zh is None:
                out.append((chunk, 'raw' if not chunk[0].isalpha() or not chunk[0].isupper() else 'proper'))
            else:
                out.append((zh, 'name:' + chunk if low in NAMES else 'zh'))
            i += n
            break
    # "Jax Briggs": half a name is worse than none
    for i in range(len(out)):
        if out[i][1].startswith('name:') and (
                (i and out[i - 1][1] == 'proper') or (i + 1 < len(out) and out[i + 1][1] == 'proper')):
            out[i] = (out[i][1][5:], 'proper')
    res = ''
    for t, _ in out:
        if not t:
            continue
        if res and re.match(r"[A-Za-z0-9(\[]", t) and re.search(r"[A-Za-z0-9%!?,.;:)\]]$", res) and not re.match(r'[)\]]', t):
            res += ' '
        elif res and ((HAN.match(t) and re.search(r'[A-Za-z]$', res)) or (HAN.search(res[-1]) and re.match('[A-Za-z]', t))):
            res += ' '
        elif res and t in '=+-*/<>&~' and len(t) == 1:
            res += ' '
        elif res and res[-1] in '=+&' :
            res += ' '
        res += t
    return res


def _numbered(word, number):
    zh = STAGES[word]
    if '-' in number and zh.startswith('第'):       # world 8-1
        return {'关': '关卡', '场': '场次', '圈': '圈数', '天': '天数'}.get(zh[3:], zh[3:]) + number
    return zh % number


def _stage(m):
    word = m[1].lower()
    return _numbered(word, m[2])


ARROWS = {'B': '←', 'F': '→', 'D': '↓', 'U': '↑', 'DF': '↘', 'DB': '↙', 'UF': '↗', 'UB': '↖'}
STAGE_WORDS = '|'.join(re.escape(w) for w in sorted(STAGES, key=len, reverse=True))
COUNT_WORDS = '|'.join(re.escape(w) for w in sorted(COUNTS, key=len, reverse=True))

T = lambda s: phrase(s.strip())


def _where(s):
    """a place to start from: levels are stages here"""
    s = s.strip()
    m = re.fullmatch(r'(%s)\s*#?\s*([A-Z]?\d[\w\-]*)(.*)' % STAGE_WORDS, s, re.I)
    if m:
        return _numbered(m[1].lower(), m[2]) + (T(m[3]) if m[3].strip() else '')
    return T(s)


# (pattern, function of the match). The first one that fits is used.
RULES = [(re.compile(p, re.I), f) for p, f in [
    # punctuation that splits a label
    (r'(.*\S)\s*!+', lambda m: T(m[1])),
    (r'(?:infinite|unlimited) (\S.*?) (?:in|at|on) (?:the )?(?!the\b)(\S.*)', lambda m: '无限' + T(m[1]) + '（' + T(m[2]) + '）'),
    (r'easy ((?:(?:[DU]?[BF]|[DU])[,+ ]*)+)moves', lambda m: '简易' + re.sub('[BDFU]+', lambda d: ARROWS[d[0].upper()], m[1].strip(), flags=re.I).replace(',', '') + '招式'),
    (r'(P[1-8]|\d+(?:st|nd|rd|th)) (\S.*) always (red|green|blue|yellow|orange|pink|white|black)', lambda m: T(m[1] + ' ' + m[2]) + '始终为' + T(m[3])),
    (r'(\S.*?) \(?a\.?k\.?a\.? (\S[^()]*)\)?', lambda m: T(m[1]) + '（又名' + T(m[2]) + '）'),
    (r'lots of (\S.*)', lambda m: '大量' + T(m[1])),
    (r'(\S.*?) (?:is|are) free', lambda m: T(m[1]) + '免费'),
    (r'(\S.*?) (P[1-8]|CPU) only', lambda m: T(m[1]) + '（仅' + m[2] + '）'),
    (r'play (\S.* (?:course|track|level|stage|game|mode))', lambda m: '游玩' + T(m[1])),
    (r'Key ?(\d+-\d+)', lambda m: '按键' + m[1]),
    (r'(\d+) ?Coins?/(\d+) ?or ?(\d+) ?Players?', lambda m: '%s币可玩%s或%s人' % (m[1], m[2], m[3])),
    (r'(\d+)Players?/(\d+)Players?', lambda m: '%s人/%s人' % (m[1], m[2])),
    (r'(\d+)[:.](\d\d)/coin', lambda m: '每币%s分%s秒' % (m[1], m[2]) if m[2] != '00' else '每币%s分钟' % m[1]),
    (r'(P[1-8]|PL[1-8]|[1-8]P)[ :]+(?!Start\b|vs\b|and\b|&)(\S.*)', lambda m: m[1].upper() + ' ' + T(m[2])),
    (r'([A-Z][a-z]{4,})-([A-Z])', lambda m: T(m[1]) + '-' + m[2]),
    (r'%p[ :]+(\S.*)', lambda m: '%p ' + T(m[1])),
    (r'Player ([1-8A-D])[ :]+(?!and\b|&|vs)(\S.*)', lambda m: '玩家%s ' % m[1] + T(m[2])),
    (r'(.*\S) now', lambda m: '立即' + T(m[1])),
    (r'(.*\S) now!* (\(.*\)|P[1-8])', lambda m: '立即' + T(m[1] + ' ' + m[2])),
    (r'(\S.*?)\s*\(([^()]*)\)\s*(\S.*)?', lambda m: T(m[1]) + '（' + T(m[2]) + '）' + (T(m[3]) if m[3] else '')),
    (r'\(([^()]*)\)', lambda m: '（' + T(m[1]) + '）'),
    (r'\[([^\[\]]*)\]', lambda m: '[' + T(m[1]) + ']'),
    (r'"([^"]*)"', lambda m: '“' + T(m[1]) + '”'),
    (r"'([^']*)'", lambda m: '“' + T(m[1]) + '”'),
    (r'(\S.*?)\s*;\s*(\S.*)', lambda m: T(m[1]) + '；' + T(m[2])),
    (r'(\S.*?)\s*:\s+(\S.*)', lambda m: T(m[1]) + '：' + T(m[2])),
    (r'(\S.*?)\s+-+\s+(\S.*)', lambda m: T(m[1]) + ' - ' + T(m[2])),
    (r'(\d+) Coins?/(\d+) (?:Credits?|Plays?)', lambda m: '%s币/%s次' % (m[1], m[2])),
    (r'(\d+) Coins?/(\d+) (?:Credits?|Plays?),? (.+)', lambda m: '%s币/%s次，' % (m[1], m[2]) + T(m[3])),
    (r'(\d+) Coins? (?:-|=|for)? ?(\d+) (?:Credits?|Plays?)', lambda m: '%s币%s次' % (m[1], m[2])),
    (r'(\S.*?), (?:and )?(\S.*)', lambda m: T(m[1]) + '，' + T(m[2])),
    # values
    (r'(?:set )?(\S.*?) (?:is )?always (?:set )?(?:=|is|at|equals?) ?(\S.*)', lambda m: T(m[1]) + '始终 = ' + T(m[2])),
    (r'set (\S.*?) (?:=|to) ?(\S.*)', lambda m: '设定' + T(m[1]) + ' = ' + T(m[2])),
    (r'(\S.*?) ?= ?(\S.*)', lambda m: T(m[1]) + ' = ' + T(m[2])),
    (r'(\S.*?) always (\d[\d,.]*%?)', lambda m: T(m[1]) + '始终为 ' + m[2]),
    (r'(\S.*?) always (red|blue|green|white|black|yellow|orange|pink|purple)', lambda m: T(m[1]) + '始终为' + T(m[2]) + '色'),
    (r'(P[1-8]|player [1-8]) (\S.*)', lambda m: T(m[1]) + ' ' + T(m[2])),
    # start
    (r'start (?:the )?(?:game )?(?:on|at|in|from) (?:the )?(\S.*)', lambda m: '从' + _where(m[1]) + '开始'),
    (r'start (?:the )?(?:game )?as (?:the )?(\S.*)', lambda m: '以' + T(m[1]) + '开始'),
    (r'(?:start|begin) (?:the )?(?:game )?with (?:an? |the )?(\S.*)', lambda m: '开局拥有' + T(m[1])),
    (r'continue with (?:an? |the )?(\S.*)', lambda m: '续关后拥有' + T(m[1])),
    (r'(\S.*?) starts? (?:the )?(?:game )?with (?:an? |the )?(\S.*)', lambda m: T(m[1]) + '开局拥有' + T(m[2])),
    (r'(\S.*?) starts? (?:the )?(?:game )?(?:on|at|in|from) (?:the )?(\S.*)', lambda m: T(m[1]) + '从' + _where(m[2]) + '开始'),
    (r'start(?:ing)? (%s)' % STAGE_WORDS, lambda m: '起始' + T('stage' if m[1].lower() == 'level' else m[1])),
    (r'warp to (?:the )?(\S.*)', lambda m: '传送到' + _where(m[1])),
    (r'go to (?:the )?(\S.*)', lambda m: '前往' + _where(m[1])),
    (r'skip to (?:the )?(\S.*)', lambda m: '跳到' + _where(m[1])),
    # choosing
    (r'select (\d+(?:st|nd|rd|th)) (\S.*)', lambda m: '选择第%s个' % re.sub(r'\D', '', m[1]) + T(m[2])),
    (r'select starting level', lambda m: '选择起始关卡'),
    (r'(?:select|choose) (?:your |the |a )?(\S.*?) to (practice|use|start with|play)', lambda m: '选择要' + T(m[2]) + '的' + T(m[1])),
    (r'(?:select|choose|pick) (?:your |the |an? )?(\S.*)', lambda m: '选择' + T(m[1])),
    (r're-?select (\S.*)', lambda m: '重新选择' + T(m[1])),
    # numbered things
    (r'(%s) (%s)' % (NUM, COUNT_WORDS), lambda m: COUNTS[m[2].lower()] % m[1]),
    (r'(%s) (?:more |extra )(%s)' % (NUM, COUNT_WORDS), lambda m: '额外' + COUNTS[m[2].lower()] % m[1]),
    (r'(stage|round|world|area|scene|mission|act|chapter|zone|wave|floor|day|lap|episode|section|loop) #?(\d+(?:-\d+)?)', _stage),
    (r'(level|lv|lvl|lv\.)\.? ?(\d+)', lambda m: '等级' + m[2]),
    (r'(item|slot|spell|magic|weapon|character|unit|option|bank|card|team|player|type|bomb|key|door|car|helper|striker|bubble|ball|event|key|button|track|song|tune|music|sound|pattern|skill|ability|accessory|gem|area|party member|member|field|coin|enemy|boss|tech|pilot|squad|slave) (?:#|no\.? ?)?(\d+|[A-H])',
     lambda m: T(m[1]) + m[2]),
    # have and have not
    (r'(?:always )?(?:have|has|got) (?:infinite|unlimited) (\S.*)', lambda m: '无限' + T(m[1])),
    (r'(?:infinite|unlimited|inf\.?|infinate|infinte) (\S.*?) for (?:the )?(\S.*)', lambda m: T(m[2]) + '无限' + T(m[1])),
    (r'(?:infinite|unlimited|inf\.?|infinate|infinte) (\S.*?) (P[1-8]|player [1-8])', lambda m: T(m[2]) + '无限' + T(m[1])),
    (r'(?:infinite|unlimited|inf\.?|infinate|infinte) (\S.*)', lambda m: '无限' + T(m[1])),
    (r'(\S.*?) (?:has|have) (?:infinite|unlimited|inf\.?) (\S.*)', lambda m: T(m[1]) + '无限' + T(m[2])),
    (r'always have (?:the )?(?:max|max\.|maximum) (\S.*)', lambda m: T(m[1]) + '始终最大'),
    (r'always have (?:a )?(?:min|min\.|minimum) (?:of )?(\S.*)', lambda m: '始终至少有' + T(m[1])),
    (r'always have full (\S.*)', lambda m: T(m[1]) + '始终全满'),
    (r'always have no (\S.*)', lambda m: '始终没有' + T(m[1])),
    (r'always have (?:an? |the )?(\S.*)', lambda m: '始终拥有' + T(m[1])),
    (r'always (?:max|max\.|maximum) (\S.*)', lambda m: T(m[1]) + '始终最大'),
    (r'(?:have|get|gain) (?:the )?(?:max|max\.|maximum) (\S.*)', lambda m: '获得最大' + T(m[1])),
    (r'have (\d[\d,.]*) (?:of )?((?:item|weapon|potion|spell)s? ?#?\d*)', lambda m: '拥有' + m[1] + '个' + T(m[2])),
    (r'have (\S.*)', lambda m: '拥有' + T(m[1])),
    (r'(?:get|gain|receive|obtain) (?:an? |the )?(\S.*?) (?:from|for|by) (?:an? |the )?(\S.*)', lambda m: '从' + T(m[2]) + '获得' + T(m[1])),
    (r'always (?:get|gain) (?:an? |the )?(\S.*)', lambda m: '始终获得' + T(m[1])),
    (r'no (\S.*?) (?:needed|required|necessary)(?: (?:to|for) (\S.*))?', lambda m: (T(m[2]) if m[2] else '') + '无需' + T(m[1])),
    (r'no (\S.*)', lambda m: '无' + T(m[1])),
    (r'never (?:lose|loose) (?:any |your |the )?(\S.*)', lambda m: '不会失去' + T(m[1])),
    (r'never get (\S.*)', lambda m: '不会' + T(m[1])),
    (r'never have (?:any )?(\S.*)', lambda m: '始终没有' + T(m[1])),
    (r'never (?:run out of|have no) (\S.*)', lambda m: '不会用尽' + T(m[1])),
    (r'(\S.*?) never (attacks?|fires?|shoots?|moves?|appears?|dies?|explodes?|drops?|falls?|wins?|miss(?:es)?|stops?|disappears?|decreases?|decrements?)( .*)?',
     lambda m: T(m[1]) + '从不' + T(m[2]) + (T(m[3]) if m[3] else '')),
    (r'(\S.*?) (?:never|don.?t|doesn.?t|do not|does not|won.?t|will not|can.?t|cannot) (\S.*)', lambda m: T(m[1]) + '不会' + T(m[2])),
    (r'(?:never|don.?t|do not|cannot|can.?t|won.?t) (\S.*)', lambda m: '不会' + T(m[1])),
    # doing
    (r'(finish|end|complete|win|beat) (?:this |the |current |the current )?(\S.*)',
     lambda m: {'win': '赢得', 'beat': '击败', 'end': '结束'}.get(m[1].lower(), '完成') + '当前' + _where(m[2])
     if re.search(r'\b(?:this|current)\b', m[0], re.I) else {'win': '赢得', 'beat': '击败', 'end': '结束'}.get(m[1].lower(), '完成') + _where(m[2])),
    (r'clear (?:this |the |current |the current )?((?:%s)\b.*)' % STAGE_WORDS, lambda m: '完成当前' + T(m[1])),
    (r'(?:select|choose) (level|round|stage) \(for practice\)', lambda m: '选择要练习的' + ('关卡' if m[1].lower() != 'round' else '回合')),
    (r'select (?:the )?(?:next |current |a )?level', lambda m: '选择' + ('下一关' if 'next' in m[0].lower() else '关卡')),
    (r'(\d+|one|two|three|1|2|3)[ -]hits? (?:to )?(?:kills?|death) ?(\S.*)?', lambda m: (T(m[2]) if m[2] else '') + {'one': '一', '1': '一', 'two': '两', '2': '两', 'three': '三', '3': '三'}.get(m[1].lower(), m[1]) + '击必杀'),
    (r'(?:one|1) hit (?:for|on) (\S.*)', lambda m: '一击打倒' + T(m[1])),
    (r'(\S.*?) (?:dies?|killed?) (?:in|with|after|by) (?:one|1|a single) (?:hit|shot|blow)', lambda m: '一击打倒' + T(m[1])),
    (r'kill (?:the )?(\S.*?) with (?:one|1) (?:hit|shot|blow)', lambda m: '一击打倒' + T(m[1])),
    (r'defeat (?:the )?(\S.*)', lambda m: '击败' + T(m[1])),
    (r'rapid fire ?(\S.*)', lambda m: '连发 ' + T(m[1])),
    (r'(\S.*?) (?:costs?) (\S.*)', lambda m: T(m[1]) + '花费' + T(m[2])),
    (r'(\S.*?) worth (\S.*)', lambda m: T(m[1]) + '价值' + T(m[2])),
    (r'play (?:the game )?as (?:the )?(\S.*)', lambda m: '使用' + T(m[1])),
    (r'play with (?:the )?(\S.*)', lambda m: '使用' + T(m[1])),
    (r'turn (?:off|on) (\S.*)', lambda m: ('关闭' if 'off' in m[0].lower()[:9] else '开启') + T(m[1])),
    (r'(?:walk|run|move|pass|go) (?:through|thru) (\S.*)', lambda m: '穿过' + T(m[1])),
    # clauses, which Chinese puts first
    (r'(\S.*?) (?:when|whenever) (\S.*)', lambda m: T(m[2]) + '时' + T(m[1])),
    (r'(\S.*?) while (\S.*)', lambda m: T(m[2]) + '时' + T(m[1])),
    (r'(\S.*?) during (?:the )?(\S.*)', lambda m: T(m[2]) + '期间' + T(m[1])),
    (r'(\S.*?) (?:until|till) (\S.*)', lambda m: T(m[1]) + '，直到' + T(m[2])),
    (r'(\S.*?) after (?:the )?(\S.*)', lambda m: T(m[2]) + '后' + T(m[1])),
    (r'after (?:the )?(\S.*)', lambda m: T(m[1]) + '后'),
    (r'(\S.*?) before (?:the )?(\S.*)', lambda m: T(m[2]) + '前' + T(m[1])),
    (r'(\S.*?) if (\S.*)', lambda m: '若' + T(m[2]) + '则' + T(m[1])),
    (r'(\S.*?) instead of (?:the )?(\S.*)', lambda m: T(m[1]) + '（代替' + T(m[2]) + '）'),
    (r'(\S.*?) thanks to (\S.*)', lambda m: T(m[1]) + '（因' + T(m[2]) + '）'),
    (r'(\S.*?) without (\S.*)', lambda m: '无需' + T(m[2]) + '即可' + T(m[1])),
    (r'(\S.*?) (?:and|&) (\S.*)', lambda m: T(m[1]) + '和' + T(m[2])),
    (r'(\S.*?) or (\S.*)', lambda m: T(m[1]) + '或' + T(m[2])),
    (r'(\d[\d,.]*) of (\d[\d,.]*)', lambda m: m[1] + '/' + m[2]),
    (r'(\S.*?) of (?:the |your )?(\S.*)', lambda m: T(m[2]) + '的' + T(m[1])),
    (r'(\S.*?) for (?:the )?(\S.*)', lambda m: T(m[2]) + '的' + T(m[1])),
    (r'(\S.*?) from (?:the )?(\S.*)', lambda m: '从' + T(m[2]) + T(m[1])),
    (r'(\S.*?) with (?:an? |the )?(\S.*)', lambda m: T(m[1]) + '（' + T(m[2]) + '）'),
    (r'(\S.*?) in (?:the )?(\S.*)', lambda m: T(m[2]) + '中' + T(m[1])),
    (r'(\S.*?) on (?:the )?(\S.*)', lambda m: T(m[2]) + '上' + T(m[1])),
    (r'(\S.*?) per (\S.*)', lambda m: '每' + T(m[2]) + T(m[1])),
    (r'(\S.*?) always (\S.*)', lambda m: T(m[1]) + '始终' + T(m[2])),
    (r'((?!\d+/\d)[^/]*[A-Za-z)][^/]*?|\d+) ?/ ?(\S.*[A-Za-z].*)', lambda m: T(m[1]) + '/' + T(m[2])),
    (r'([A-Za-z][^\\]*)\\([A-Za-z].*)', lambda m: T(m[1]) + '\\' + T(m[2])),
    (r'(level|stage|round|world|area|mission) (\d[\w\-]*) (\S.*)', lambda m: _numbered(m[1].lower(), m[2]) + T(m[3])),
    (r'(\S.*?) (%s)' % NUM, lambda m: T(m[1]) + m[2]),
]]

# nothing in these to translate
PLAIN = re.compile(r"[\W\d_]*|[\W\d_]*[A-Za-z]?[\W\d_]*|(?:0x)?[0-9A-Fa-f]{1,4}h?|\W*[A-Z]{1,2}\d+\W*|[$£€]?\d[\d,.]*\s?(?:%|p|c|x|K|k|M|kHz|MHz|Hz|KHz|KB|MB|s|ms)?")


@functools.lru_cache(maxsize=None)
def phrase(text):
    text = re.sub(r'\s+', ' ', text).strip()
    if not text or text in LINES:
        return LINES.get(text, text)
    if text in LEARNED:
        return LEARNED[text]
    low = text.lower()
    if low in TERMS and text not in ('A', 'US'):
        return TERMS[low]
    if PLAIN.fullmatch(text) and low not in COUNTS:
        return text
    for pattern, build in RULES:
        m = pattern.fullmatch(text)
        if m:
            return build(m)
    return _glossary(text)


def use(name=None):
    """add the terms of another file, for a field with its own vocabulary"""
    TERMS.clear()
    TERMS.update(COMMON)
    if name:
        TERMS.update(_load_terms(name)[0])
    phrase.cache_clear()


def learn(lines):
    """use these lines too, and the names in them; for the cheats only"""
    LEARNED.update(lines)
    NAMES.update(_load_terms('terms_names.txt')[0])
    TERMS.update({k: v for k, v in _load_terms('terms_names.txt')[0].items() if k not in TERMS})
    for en, zh in lines.items():
        low = en.lower()
        if low in NAMES or (low not in TERMS and len(en.split()) <= 3 and re.fullmatch(r"[A-Za-z][A-Za-z' .\\-]+", en)):
            TERMS[low] = zh
    phrase.cache_clear()


def tidy(text):
    text = re.sub(r'(?<=[\u3400-\u9fff，。；：（）“”])\s+(?=[\u3400-\u9fff，。；：（）“”])', '', text)
    text = re.sub(r'\s{2,}', ' ', text)
    text = re.sub(r'的的+', '的', text)
    return text.strip()


def leftovers(text):
    """English words still in a translation, leaving out codes and initials"""
    return [w for w in re.findall(r"[A-Za-z][A-Za-z'\-]{2,}", text) if not w.isupper()]


def label(text):
    """translate a label, keeping the blanks around it; None if it stays as it is"""
    core = text.replace('Û', ' -').replace('  -', ' -').strip()     # a long dash in some files
    if not core:
        return None
    for lines in (LINES, LEARNED, MACHINE_LINES):
        if core in lines:
            zh = lines[core]
            break
    else:
        zh = tidy(phrase(QUOTED.sub('“\\1”', core)))
    if zh == core or not HAN.search(zh):
        return None
    lead = text[:len(text) - len(text.lstrip())]
    return lead + zh + text[len(text.rstrip()):]
