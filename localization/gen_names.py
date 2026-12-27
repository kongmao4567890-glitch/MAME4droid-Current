"""Make names_zh.lst, the Chinese names of the systems in the game list.

usage: gen_names.py <listxml of the old MAME> <listxml of this MAME> > names_zh.lst

names_base.lst is a list made by players for an older MAME.  Its titles are
matched to the English ones of that version, so that sets which are new or were
renamed since get the right title too; names_more.txt has titles it lacks.  The
notes in brackets (region, revision, set) are translated here.  Every line is
<short name> TAB <Chinese name> TAB <pinyin, for sorting and searching> TAB
<initials of the pinyin, for searching>.  That is MAME's own format but for the
initials, which the patched ui/systemlist.cpp reads; it needs a UTF-8 byte order
mark.
"""
import collections
import html
import os
import re
import sys

import pypinyin

import translate

HERE = os.path.dirname(os.path.abspath(__file__))
HAN = re.compile('[\u3400-\u9fff]')
GROUP = re.compile(r'\s*\(((?:[^()]|\([^()]*\))*)\)')

REGION = {
    'world': '世界版', 'us': '美版', 'usa': '美版', 'europe': '欧版', 'euro': '欧版', 'european': '欧版', 'japan': '日版',
    'japanese': '日版', 'asia': '亚版', 'korea': '韩版', 'korean': '韩版', 'china': '中国版', 'chinese': '中文版',
    'taiwan': '台版', 'hong kong': '港版', 'germany': '德版', 'german': '德版', 'spain': '西班牙版', 'spanish': '西班牙版',
    'hispanic': '西班牙语版', 'italy': '意大利版', 'italian': '意大利版', 'france': '法版', 'french': '法版',
    'english': '英文版', 'uk': '英国版', 'russia': '俄版', 'russian': '俄版', 'brazil': '巴西版', 'australia': '澳大利亚版',
    'new zealand': '新西兰版', 'malaysia': '马来西亚版', 'greece': '希腊版', 'greek': '希腊版', 'finland': '芬兰版',
    'sweden': '瑞典版', 'swedish': '瑞典版', 'norway': '挪威版', 'denmark': '丹麦版', 'danish': '丹麦版', 'dutch': '荷兰版',
    'netherlands': '荷兰版', 'holland': '荷兰版', 'belgium': '比利时版', 'austria': '奥地利版', 'switzerland': '瑞士版',
    'portugal': '葡萄牙版', 'portuguese': '葡萄牙版', 'poland': '波兰版', 'hungary': '匈牙利版', 'hungarian': '匈牙利版',
    'czech': '捷克版', 'turkey': '土耳其版', 'turkish': '土耳其版', 'mexico': '墨西哥版', 'mexican': '墨西哥版',
    'argentina': '阿根廷版', 'canada': '加拿大版', 'peru': '秘鲁版', 'south africa': '南非版', 'israel': '以色列版',
    'thailand': '泰国版', 'indonesia': '印尼版', 'singapore': '新加坡版', 'philippines': '菲律宾版', 'vietnam': '越南版',
    'latin america': '拉丁美洲版', 'south america': '南美版', 'north america': '北美版', 'america': '美版',
    'american': '美版', 'international': '国际版', 'export': '出口版', 'oversea': '海外版', 'overseas': '海外版',
    'hispano': '西班牙语版', 'oceania': '大洋洲版', 'scandinavia': '北欧版', 'croatia': '克罗地亚版', 'slovenia': '斯洛文尼亚版',
    'yugoslavia': '南斯拉夫版', 'bulgaria': '保加利亚版', 'romania': '罗马尼亚版', 'ukraine': '乌克兰版', 'iceland': '冰岛版',
    'arabic': '阿拉伯语版', 'arab': '阿拉伯语版', 'hebrew': '希伯来语版', 'british': '英国版', 'england': '英国版',
    'california': '加利福尼亚版', 'nevada': '内华达版', 'cyrillic': '西里尔文版', 'multi-language': '多语言版',
    'multilanguage': '多语言版', 'multi-lingual': '多语言版', 'bilingual': '双语版',
}
WORDS = {
    'bootleg': '盗版', 'hack': '修改版', 'prototype': '原型版', 'proto': '原型版', 'demo': '演示版', 'older': '较旧版',
    'newer': '较新版', 'old': '旧版', 'new': '新版', 'earlier': '较早版', 'early': '早期版', 'later': '较晚版', 'late': '后期版',
    'latest': '最新版', 'original': '原版', 'alternate': '替换版', 'alt': '替换版', 'alternate set': '替换版',
    'alt version': '替换版', 'alternative': '替换版', 'unknown': '未知', 'unprotected': '无保护版', 'protected': '有保护版',
    'encrypted': '加密版', 'unencrypted': '未加密版', 'not encrypted': '未加密版', 'decrypted': '已解密版',
    'harder': '加难版', 'hard': '困难版', 'easier': '简易版', 'easy': '简易版', 'faster': '加速版', 'slower': '减速版',
    'location test': '试营业版', 'loc. test': '试营业版', 'location test version': '试营业版', 'beta': '测试版',
    'test version': '测试版', 'preview': '预览版', 'sample': '样品版', 'pre-release': '预发行版', 'prerelease': '预发行版',
    'unreleased': '未发行', 'incomplete': '不完整', 'bad dump': '坏档', 'censored': '删减版', 'uncensored': '无删减版',
    'upright': '立式机台', 'cocktail': '桌式机台', 'cockpit': '驾驶舱机台', 'deluxe': '豪华版', 'sit-down': '坐式机台',
    'sitdown': '坐式机台', 'sit down': '坐式机台', 'standard': '标准版', 'std': '标准版', 'handheld': '掌机', 'tabletop': '桌面机',
    'twin': '双机版', 'single': '单机版', 'dual': '双屏版', 'vertical': '纵版', 'horizontal': '横版', 'widescreen': '宽屏版',
    'joystick': '摇杆版', 'trackball': '轨迹球版', 'spinner': '旋钮版', 'analog': '模拟量版', 'digital': '数字版',
    'joystick version': '摇杆版', 'trackball version': '轨迹球版', 'server': '服务器', 'client': '客户端', 'master': '主机',
    'slave': '从机', 'link': '联机版', 'satellite': '卫星机', 'main unit': '主机', 'sub unit': '副机', 'main': '主机',
    'color': '彩色版', 'colour': '彩色版', 'black and white': '黑白版', 'b&w': '黑白版', 'mono': '黑白版', 'cd': '光盘版',
    'dvd': '光盘版', 'cartridge': '卡带版', 'cart': '卡带版', 'floppy based': '软盘版', 'floppy': '软盘版', 'no cd': '无光盘版',
    'gambling': '赌博版', 'medal': '代币版', 'medal game': '代币版', 'amusement': '娱乐版', 'free play': '免费游玩版',
    'conversion kit': '改装套件', 'conversion': '改装版', 'upgrade': '升级版', 'update': '更新版', 'upgrade kit': '升级套件',
    'kit': '套件', 'clone': '仿制版', 'rebuild': '重制版', 'homebrew': '自制版', 'fixed': '修正版', 'patched': '补丁版',
    'bugfix': '修正版', 'debug': '调试版', 'final': '最终版', 'release': '发行版', 'retail': '零售版', 'english speech': '英语语音',
    'german speech': '德语语音', 'french speech': '法语语音', 'italian speech': '意大利语语音', 'spanish speech': '西班牙语语音',
    'french/german speech': '法语/德语语音', 'atari': '雅达利', 'sega': '世嘉', 'konami': '科乐美', 'namco': '南梦宫',
    'capcom': '卡普空', 'nintendo': '任天堂', 'taito': '太东', 'jaleco': '杰力科', 'irem': 'Irem', 'neo-geo': 'NEO·GEO',
    'mega play': 'Mega Play', 'poker': '扑克', 'demo version': '演示版', 'special': '特别版', 'special edition': '特别版',
    'limited edition': '限定版', 'censored version': '删减版', 'adult': '成人版', 'light': '轻量版', 'mini': '迷你版',
    'console': '主机', 'incorrect': '不正确', 'dump': '提取档', 'hacked': '修改版', 'hacked?': '修改版？', 'unlicensed': '无授权',
    'ntsc': 'NTSC', 'pal': 'PAL', 'secam': 'SECAM', 'newer hardware': '新硬件', 'older hardware': '旧硬件',
    'new hardware': '新硬件', 'old hardware': '旧硬件', 'different hardware': '不同硬件', 'discrete': '分立元件',
    'location': '试营业版', 'development': '开发版', 'dev': '开发版', 'evaluation': '评估版', 'engineering sample': '工程样品',
    'graphics hack': '图形修改版', 'speedup hack': '加速修改版', 'title screen hack': '标题修改版', 'unk': '未知',
    'bios': 'BIOS', 'cocktail version': '桌式机台', 'upright version': '立式机台', 'vertical version': '纵版',
    'horizontal version': '横版', 'japanese version': '日版', 'no protection': '无保护', 'top loader': '顶部装载',
    
    '50 bonus': '50 奖金', 'banking address hack': '分页地址修改版', 'compact': '紧凑版',
    'mod2 type': '改 2 型', 'mod 2 type': '改 2 型', 'cash and tokens': '现金与代币', 'plug and play': '即插即玩',
    'version?': '版本？', 'non north america': '北美以外版', 'non north usa': '北美以外版', 'raiden sounds bootleg': '雷电音效盗版',
    'salter fitness bike': 'Salter 健身车', 'salter fitness stepper': 'Salter 踏步机', 'glasgow program': '格拉斯哥程序', 'budapest program': '布达佩斯程序',
    'italian gambling game': '意大利赌博游戏', 'twin setup': '双机设定', 'out run upgrade': 'Out Run 升级版', 'london upgrade': '伦敦升级版',
    '3-in-1 with cookie & bibi & hyperman': '3 合 1，含饼干与比比、HyperMan', 'win bet': '赢注版',
    'korean board': '韩版基板', 'mega drive handheld': '世嘉五代掌机', 'dev kit': '开发套件', 'near final': '接近最终版', 'later build': '较晚版本',
    'early build': '早期版本', 'no level select': '无选关', 'alternative levels': '替换关卡', 'no bonus game': '无奖励关', 'gamest review build': 'Gamest 评测版',
    'arcadia review build': 'ARCADIA 评测版', 'no jackpot spin': '无大奖转动', '32-bit': '32 位', '32-bits': '32 位', 'backdoor': '后门版', 'patent': '专利版',
    'original program': '原版程序', 'bad': '坏档', 'bad?': '可能坏档', 'older pcb': '较旧基板', 'newer pcb': '较新基板', 'single pcb': '单基板',
    'changed version text': '改版本文字', 'mini arcade': '迷你街机', 'mini-arcade': '迷你街机', 'alt question rom': '替换题库 ROM',
    'earlier code base': '较早代码', 'blue tab board': '蓝色 TAB 基板', 'enhanced': '增强版', 'dual game': '双游戏',
    'dual screen with demux adapter': '双屏带分离转接板', 'dual screen': '双屏', 'dual program': '双程序', '8" floppy': '8 英寸软盘',
    '5.25" floppy': '5.25 英寸软盘', 'analog controls': '模拟量操控', 'terminal': '终端', 'prototype? with adult pictures': '原型版？带成人图片',
    'alternate rom format': '替换 ROM 格式', 'mask rom sprites': '掩膜 ROM 图块', 'interleaved gfx': '交错图形',
    'custom encrypted cpu block': '定制加密 CPU 模块', 'revised code': '修订代码', 'deluxe sitdown': '豪华坐式机台', 'single board': '单基板',
    "1987 'shot-in-the-corner' bug fix": '1987 修正角落射击错误', 'alternate rom board': '替换 ROM 基板', 'buggy': '有错误', 'level select': '可选关',
    'host': '主机', 'green board': '绿色基板', 'red board': '红色基板', 'blue board': '蓝色基板', 'redemption': '奖票版', 'green version': '绿色版',
    'larger roms': '较大 ROM', 'bigger roms': '较大 ROM', 'smaller roms': '较小 ROM', 'bugfixed': '修正版', 'with nudity': '带裸露内容',
    'blue-green-red dots': '蓝绿红点', '8-way joystick': '8 方向摇杆', 'license expired': '授权过期', 'main screens': '主画面',
    'fast deal': '快速发牌', 'yellow case': '黄色外壳', 'orange/white case': '橙白外壳', 'yellow/white case': '黄白外壳', 'all cash': '全现金',
    'no girls hack': '无美女修改版', 'no girls': '无美女', 'type 02 program': '02 型程序', 'type 01 program': '01 型程序',
    'alternate gfx roms': '替换图形 ROM', 'alt gfx': '替换图形', 'extension': '扩展版', 'usa long pcb': '美版长基板', 'bet stops all': '下注键停止全部',
    'take stops all': '收取键停止全部', '3 board stack': '三层基板', 'earliest': '最早版', 'dedicated': '专用机台', '7 digits': '7 位数',
    'sex questions': '两性题目', 'alt protection': '替换保护', 'ride-on': '骑乘机台', 'mini ride-on': '迷你骑乘机台', 'adjustable prize': '奖品可调',
    'lower %': '较低返奖率', 'new style stick': '新式摇杆', '3x3 deal': '3x3 发牌', 'different colors': '不同配色', 'alt rom fill': '替换 ROM 填充',
    'alt board': '替换基板', 'non-encrypted program': '未加密程序', 'not protected': '无保护版', 'bingo/fever': '宾果/狂热',
    'coin dropper': '出币机', 'low program': '低赔率程序', 'high program': '高赔率程序', '8bit board': '8 位基板', 'z80 sound cpu': 'Z80 声音 CPU',
    'mint/pink': '薄荷绿/粉红', 'purple': '紫色', 'pink': '粉红色', 'blue': '蓝色', 'red': '红色', 'green': '绿色', 'yellow': '黄色', 'white': '白色', 'black': '黑色',
    'non-cartridge': '非卡带版', 'stand-alone': '单机版', 'dedicated twin cabinet': '专用双人机台', 'protocol': '协议版', '32 voice': '32 音色',
    'satellite board': '卫星基板', 'pneumatic buttons': '气动按键', 'sound': '声音', 'sound & backup': '声音与备份', 'live': '现场版',
    'without title': '无标题', 'cards selector': '纸牌选择', 'sasi hard disk': 'SASI 硬盘', 'unknown rev': '未知修订版', 'remake': '重制版',
    'tv part': '电视部分', 'newer sound program': '较新声音程序', 'older sound program': '较旧声音程序', 'gfx': '图形', 'program': '程序',
    'two pair or better': '两对以上', 'aces or better': '对 A 以上', 'jacks or better': '对 J 以上', 'tens or better': '对 10 以上', 'fewer lives': '生命较少', 'more lives': '生命较多', 'two players': '双人', 'four players': '四人',
    'full': '完整版', 'fully': '完全', 'first': '首版', 'second': '第二版', 'newest': '最新版', 'oldest': '最旧版', 'and': '与',
}
UNITS = {'players': '人游戏', 'player': '人游戏', 'p': '人游戏', 'line': '线', 'lines': '线', 'cards': '张牌', 'card': '张牌',
         'reels': '转轮', 'reel': '转轮', 'button': '按钮', 'buttons': '按钮', 'cylinders': '气缸', 'credits': '点数'}


def read_xml(path):
    res = {}
    text = open(path, encoding='utf-8').read()
    for m in re.finditer(r'<machine name="([^"]+)"([^>]*)>\s*<description>([^<]*)', text):
        if 'isdevice="yes"' in m[2] or 'runnable="no"' in m[2]:
            continue
        parent = re.search(r'cloneof="([^"]+)"', m[2])
        res[m[1]] = html.unescape(m[3]).strip(), parent and parent[1]
    return res


# words around the name of a fruit machine
BEHIND = {'club': '俱乐部版', 'casino': '赌场版', 'classic': '经典版', 'arcade': '街机版', 'deluxe': '豪华版', 'showcase': '展示版',
          'gold': '黄金版', 'platinum': '白金版', 'bingo': '宾果版', 'plus': '加强版', 'special edition': '特别版', 'single': '单台版',
          'new': '新版', 'sp98': 'SP98', 'junior': '初级版', 'jackpot': '大奖版', 'dx': '豪华版', 'championship': '锦标赛版',
          'bios': 'BIOS', 'special': '特别版', 'extra': '加强版', 'original': '原版', 'music': '音乐版'}
BEFORE = {'prize': '奖品版', 'club': '俱乐部版', 'casino': '赌场版', 'showcase': '展示版', 'classic': '经典版'}


POKER = [
    ('Black Cherry', '黑樱桃'), ('Chaos', '混沌'), ('Clear EEPROM Chip', '清除 EEPROM 芯片'), ('Gold, Silver & Bronze', '金银铜'),
    ('Hearts Sequential Royal', '红桃顺序皇家同花顺'), ('Red, White & Blue', '红白蓝'), ('Cherry Bar', '樱桃 BAR'), ('Hot Peppers', '辣椒'),
    ('with 3 Aces', '附三张 A'), ('Jewels', '珠宝'), ("Jake's Jacks", '杰克的 J'), ('5 decks', '五副牌'),
    ('5-in-1', '5 合 1'), ('Multi-Poker', '多重扑克'), ('Earth Quake', '地震'), ('Hurricane', '飓风'), ('Patriot', '爱国者'),
    ('International', '国际版'), ('with 3 Jacks', '附三张 J'), ('Silver', '白银'), ('River', '河流'), ("10's or Better", '对 10 以上'), ("9's or Better", '对 9 以上'), ("8's or Better", '对 8 以上'), ('10s or Better', '对 10 以上'),
    ('One Eyed Jacks', '独眼 J'), ('Full House', '葫芦'), ('Black Jack', '二十一点'), ('French', '法语版'), ('Spanish', '西班牙语版'),
    ('4 of a Kind', '四条'), ("featuring 'Your Property' Royals", '附自选场馆皇家同花顺'), ('Spades Sequential Royal', '黑桃顺序皇家同花顺'),
    ('Seq Royal Flush', '顺序皇家同花顺'), ('No Faces Pay the', '无人头牌赔付'), ("Joker's Revenge", '小丑的复仇'),
    ('Operator selectable special', '经营者可选特别版'), ('Standard Draw with', '标准换牌 附'),
    ("Faces 'n' Deuces", '人头与 2'), ('Deuces Joker Wild', '小丑与 2 百搭'), ('Barbaric Decues Wild', '野蛮 2 百搭'), ('Loose Deuce', '宽松 2'),
    ('Deuces Wild', '2 百搭'), ('Royal Deuces', '皇家 2'), ('Standard Draw Poker', '标准换牌扑克'), ('Draw Poker', '换牌扑克'),
    ('Double Down Stud', '加倍梭哈'), ('Double Double Bonus', '双倍双倍奖金'), ('Double Bonus', '双倍奖金'), ('Triple Bonus', '三倍奖金'),
    ('4 of a Kind Bonus', '四条奖金'), ('Ace$ Bonus', 'A 奖金'), ('Bonus Poker Deluxe', '奖金扑克豪华版'), ('Joker Poker', '小丑扑克'),
    ('Two Pair or Better', '两对以上'), ('Tens or Better', '对 10 以上'), ('Jacks or Better', '对 J 以上'), ('Aces or Better', '对 A 以上'),
    ('Aces and Faces', 'A 与人头'), ('White Hot Aces', '白热 A'), ('Super Aces', '超级 A'), ('Wild Sevens', '百搭 7'), ('Lucky Deal', '幸运发牌'),
    ('Treasure Chest', '宝箱'), ('Shockwave', '冲击波'), ('Double Double', '双倍双倍'), ('Double Jackpot', '双倍大奖'), ('Double Diamond', '双钻石'),
    ('Wild Star Red White & Blue', '百搭星 红白蓝'), ('Red White & Blue', '红白蓝'), ('Wild Cherry', '百搭樱桃'), ('Super Joker', '超级小丑'),
    ('Spin Til You Win', '转到赢为止'), ('Sizzling Sevens', '火热七'), ('Jackpot Jungle', '大奖丛林'), ('Five Times Pay', '五倍奖金'),
    ('Haywire', '失控'), ('Gambler', '赌徒'), ('Diamond', '钻石'), ('Jackpot', '大奖'), ('Wild', '百搭'), ('Deuces', '2'),
    ('Multi-Game', '合集'), ('4 in 1', '4 合 1'), ('Blackjack', '二十一点'), ('Keno', '基诺'), ('4th of July Slots', '国庆日老虎机'), ('Slots', '老虎机'),
    ('Set Chip', '设定芯片'), ('Wingboard', '扩展板'), ('Skyline Casino', '天际线赌场'), ('Nevada', '内华达'), ('Poker', '扑克'), ('Bonus', '奖金'),
    ('Super', '超级'), ('Double', '双倍'), ('Triple', '三倍'), ('Aces', 'A'), ('Ace', 'A'), ('Deluxe', '豪华版'), ('Plus', '加强版')]


def split(name):
    """the title and the notes behind it"""
    m = re.fullmatch(r'([^()]+?)\s*((?:\([^()]*\)\s*)*)(v[A-Z]?\.?\d[\w.?]*)\s*((?:\((?:[^()]|\([^()]*\))*\)\s*)*)', name)
    if m:
        return m[1].strip(), [g.strip() for g in GROUP.findall(m[2])] + [m[3]] + [g.strip() for g in GROUP.findall(m[4])]
    m = re.search(r'\s*(?:\((?:[^()]|\([^()]*\))*\)\s*)+$', name)
    if not m or not m.start():
        return name.strip(), []
    return name[:m.start()].strip(), [g.strip() for g in GROUP.findall(m[0])]


def fold(title):
    return re.sub(r'[^\w]+', '', title.lower().replace('&', 'and')) or title.lower()


class Names:
    def __init__(self, old, base):
        votes = collections.defaultdict(collections.Counter)
        for short, zh in base.items():
            if short in old and HAN.search(zh):
                title, zh_title = split(old[short][0])[0], split(zh)[0]
                votes[fold(title)][zh_title] += 1 if old[short][1] else 3
        self.titles = {en: c.most_common(1)[0][0] for en, c in votes.items()}
        self.missing = collections.Counter()

    def add(self, path):
        for line in open(path, encoding='utf-8'):
            if line.strip() and not line.startswith('#'):
                en, zh = line.rstrip('\n').split(' => ')
                self.titles[fold(en)] = zh

    def title(self, en):
        """a Chinese title, or None"""
        m = re.fullmatch(r"(Player's Edge(?: Plus)?|Montana Choice) \((.*?)\) (.*)", en)
        if m:
            kind = re.sub(r'\s*\?\?$', '', m[3])
            for a, b in POKER:
                kind = re.sub(r'(?<![\w])%s(?![\w])' % re.escape(a), b, kind)
            maker = {"Player's Edge": '游戏者的利刃', "Player's Edge Plus": '游戏者的利刃 加强版', 'Montana Choice': '蒙大拿之选'}[m[1]]
            return '%s（%s）%s' % (maker, m[2], re.sub(r'(?<=[\u3400-\u9fff]) (?=[\u3400-\u9fff])', '', kind))
        if fold(en) in self.titles:
            return self.titles[fold(en)]
        if ' / ' in en:
            parts = [self.title(x) for x in en.split(' / ')]
            found = list(dict.fromkeys(x for x in parts if x))
            return ' / '.join(found) if found else None
        m = re.fullmatch(r'Multi-Action (\S+)', en)
        if m:
            return '多重行动 ' + m[1]
        m = re.fullmatch(r'S-Plus (SET\d+) Set chip', en)
        if m:
            return 'S-Plus %s 设定芯片' % m[1]
        m = re.fullmatch(r"unknown '(.*?)'", en, re.I)
        if m:
            return '未知的“%s”' % m[1]
        m = re.fullmatch(r'The (\S.*)', en, re.I)
        if m and fold(m[1]) in self.titles:
            return self.titles[fold(m[1])]
        if len(en) > 5 and fold('The ' + en) in self.titles:
            return self.titles[fold('The ' + en)]
        m = re.fullmatch(r'(\S.*) (%s)' % '|'.join(BEHIND), en, re.I)
        if m:
            zh = self.title(m[1])
            if zh:
                return zh + ' ' + BEHIND[m[2].lower()]
        m = re.fullmatch(r'(%s) (\S.*)' % '|'.join(BEFORE), en, re.I)
        if m:
            zh = self.title(m[2])
            if zh:
                return zh + ' ' + BEFORE[m[1].lower()]
        m = re.fullmatch(r'(Super|New|Mega) (\S.*)', en)
        if m:
            zh = self.titles.get(fold(m[2]))
            if zh and len(m[2]) > 3:
                return {'Super': '超级', 'New': '新', 'Mega': '巨型'}[m[1]] + self.gap(zh)
        m = re.fullmatch(r'(Deal or No Deal|Monopoly|Cluedo|Coronation Street|Eastenders|Cops \'n\' Robbers) (\S.*)', en)
        if m:
            zh = self.title(m[2])
            return '%s - %s' % (self.titles[fold(m[1])], zh or m[2])
        # a known series with a subtitle, or with a number behind it
        m = re.fullmatch(r'(.{4,}?)(?::| -) (\S.*)', en)
        if m and fold(m[1]) in self.titles:
            return '%s - %s' % (self.titles[fold(m[1])], self.titles.get(fold(m[2])) or m[2])
        m = re.fullmatch(r'(.{4,}?) (\d+|I{1,3}|I?V|VI{0,3}|IX|X)((?::| -) (\S.*))?', en)
        if m and fold(m[1]) in self.titles:
            tail = m[4] and (self.titles.get(fold(m[4])) or m[4])
            return '%s %s' % (self.titles[fold(m[1])], m[2]) + (' - ' + tail if tail else '')
        return None

    def note(self, s):
        """one of the notes in brackets"""
        parts = re.split(r'([,;] ?| / |/(?=[A-Za-z]{3}))', s)
        res = ''.join(self.part(x) if i % 2 == 0 else {',': '，', ';': '；'}.get(x.strip(), x) for i, x in enumerate(parts))
        return res

    def part(self, s):
        s = s.strip()
        low = s.lower()
        if not s:
            return s
        if low.endswith('?') and len(s) > 1:
            return self.part(s[:-1]) + '？'
        if low in REGION:
            return REGION[low]
        if low in WORDS:
            return WORDS[low]
        rules = (
            (r'display ([A-Z]*\d[\w.]*)', lambda m: '显示程序 ' + m[1]),
            (r'(\d(?:[/-]\d)?) [Pp]layers? ver(?:\.|sion)? (\w+)', lambda m: '%s 人游戏，版本 %s' % (m[1], m[2])),
            (r'(?!bootleg|for |hack)(\S[^,]*?) (?:rev\.?|Rev\.?|revision) ([A-Z0-9.]{1,4})', lambda m: '%s 修订版 %s' % (self.part(m[1]), m[2])),
            (r'(?:ver\.?|version|Ver\.?|Version) ([A-Z0-9][\w.]*)', lambda m: '版本 ' + m[1]),
            (r'(?:Mod ?(\d) )?type (\w+)', lambda m: ('改 %s ' % m[1] if m[1] else '') + '类型 ' + m[2]),
            (r'([£\d/p]+) stake', lambda m: '赌注 ' + m[1]),
            (r'([£\d/p]+) stake (.*jackpot)', lambda m: '赌注 %s，%s' % (m[1], self.part(m[2]))),
            (r'([£$\d/p]+) (token )?jackpots?', lambda m: ('代币' if m[2] else '') + '大奖 ' + m[1]),
            (r'(\d+) jackpot points?', lambda m: '大奖 %s 分' % m[1]),
            (r'(?:payout percentage )(\d+)', lambda m: '返奖率 %s%%' % m[1]),
            (r'([\d%-]+) payout', lambda m: '返奖率 ' + m[1]),
            (r'checksum (\w+)', lambda m: '校验和 ' + m[1]),
            (r'model (\S+)', lambda m: '型号 ' + m[1]),
            (r'(\S.*) chipset', lambda m: m[1] + ' 芯片组'),
            (r'(\S+) motor', lambda m: m[1] + ' 马达'),
            (r'(\S.*) video board', lambda m: m[1] + ' 显示基板'),
            (r'(\S.*) sound board', lambda m: m[1] + ' 声音基板'),
            (r'(\S.*) label (V\d+)', lambda m: '%s 标签 %s' % (m[1], m[2])),
            (r'(\S+) protected', lambda m: m[1] + ' 保护'),
            (r'(\S+) based', lambda m: '基于 ' + m[1]),
            (r'(\d{4}) copy(?:right|ryight)', lambda m: m[1] + ' 年版权'),
            (r'(?:includes|with) (\d+) songs', lambda m: '含 %s 首歌' % m[1]),
            (r'parts ([\d &]+)', lambda m: '部分 ' + m[1].replace('&', '与')),
            (r'(\d+) (lives|levels|bumpers)', lambda m: m[1] + {'lives': ' 条命', 'levels': ' 关', 'bumpers': ' 个缓冲器'}[m[2]]),
            (r'(\d+) (?:board|pcb) set', lambda m: m[1] + ' 块基板'),
            (r'(\S.*?) \((.*)\)', lambda m: '%s（%s）' % (self.part(m[1]), self.note(m[2]))),
            (r'(\S.*) (?:license|licence)', lambda m: WORDS.get(m[1].lower(), m[1]) + ' 授权'),
            (r'licensed (?:to|from|by) (\S.*)', lambda m: WORDS.get(m[1].lower(), m[1]) + ' 授权'),
            (r'set (\w+)', lambda m: '第 %s 套' % m[1]),
            (r'(?:alt(?:ernate)?|alternative) set (\w+)', lambda m: '替换版第 %s 套' % m[1]),
            (r'(\S.*?) set (\w{1,2})', lambda m: '%s第 %s 套' % (self.part(m[1]), m[2])),
            (r'(\S.*?) set', lambda m: self.part(m[1])),
            (r'(?:revision|rev\.?|r(?=\d))\s*([\d.]+\w*|[A-Z]{1,2}\d*|\S*\d\S*)(?: (\S.*))?', lambda m: self.tail('修订版 ' + m[1], m[2])),
            (r'(?:version|ver\.?|v\.)\s*([\d.]+\w*(?:-\w+)*|[A-Z]{1,3}(?:-[A-Z])?|\S*\d\S*)(?: (\S.*))?', lambda m: self.tail('版本 ' + m[1], m[2])),
            (r'(\S.*) (?:version|ver\.?)', lambda m: self.version(m[1])),
            (r'(\S.*) revision', lambda m: self.part(m[1]) + '修订版'),
            (r'(\d+)[- ]?(%s)' % '|'.join(UNITS), lambda m: m[1] + ' ' + UNITS[m[2].lower()]),
            (r'(%s)[ ,]+(\S.*)' % '|'.join(sorted(REGION, key=len, reverse=True)), lambda m: self.region(m[1], m[2])),
            (r'(\S.*) (%s)' % '|'.join(sorted(REGION, key=len, reverse=True)), lambda m: self.gap(self.part(m[1]), True) + REGION[m[2].lower()]),
            (r'(?:(\S.*) )?bootleg of (\S.*)', lambda m: (self.part(m[1]) + ' ' if m[1] else '') + self.name(m[2]) + ' 的盗版'),
            (r'bootleg (?:on|using|with|for|from) (\S.*?)( hardware)?', lambda m: '%s%s盗版' % (self.name(m[1]), ' 硬件' if m[2] else ' ')),
            (r'(\S.*) bootleg', lambda m: self.part(m[1]) + ' 盗版'),
            (r'bootleg (\S.*)', lambda m: '盗版 ' + self.part(m[1])),
            (r'(?:(\S.*) )?hack of (\S.*)', lambda m: (self.part(m[1]) + ' ' if m[1] else '') + self.name(m[2]) + ' 的修改版'),
            (r'(\S.*) hack', lambda m: self.part(m[1]) + ' 修改版'),
            (r'(\S.*) hardware', lambda m: self.name(m[1]) + ' 硬件'),
            (r'(\S.*) (?:prototype|proto)', lambda m: self.part(m[1]) + ' 原型版'),
            (r'(?:prototype|proto) (\S.*)', lambda m: '原型版 ' + self.part(m[1])),
            (r'(\S.*) (?:conversion(?: kit)?)', lambda m: self.name(m[1]) + ' 改装版'),
            (r'(?:location test|loc\. test) (\S.*)', lambda m: '试营业版 ' + self.part(m[1])),
            (r'(\S.*) (?:speech)', lambda m: self.part(m[1]).replace('版', '语') + '语音'),
            (r'(\S.*) (?:edition)', lambda m: self.part(m[1]) + '版'),
            (r'(\S.*) (?:sound)', lambda m: self.part(m[1]) + ' 音效'),
            (r'(\S.*) (?:label)', lambda m: self.part(m[1]) + ' 标签'),
            (r'for (\S.*)', lambda m: self.part(m[1]) + ' 用'),
            (r'with (\S.*)', lambda m: '带 ' + self.part(m[1])),
            (r'without (\S.*)', lambda m: '无 ' + self.part(m[1])),
            (r'on (\S.*)', lambda m: self.name(m[1]) + ' 上'),
            (r'(\d[\d/.\-]*\w?) (\S.*)', lambda m: m[1] + ' ' + self.part(m[2])),
            (r'(\S.*) (\d[\d/.\-]*\w?)', lambda m: self.part(m[1]) + ' ' + m[2]),
        )
        for pattern, action in rules:
            m = re.fullmatch(pattern, s, re.I)
            if m:
                return action(m)
        return self.titles.get(fold(s)) if fold(s) in self.titles and len(s) > 6 else s

    def region(self, where, rest):
        zh = self.part(rest)
        if not HAN.search(zh) and not re.search(r'\d|^[A-Z]$', zh):
            return where + ' ' + rest            # a name: World Games
        return REGION[where.lower()] + self.gap(zh)

    def name(self, s):
        return self.title(s) or self.part(s)

    def version(self, s):
        zh = self.part(s)
        return zh if zh.endswith('版') else zh + (' 版本' if HAN.search(zh) is None or re.search(r'\d', zh) else '版')

    def tail(self, head, rest):
        return head + (' ' + self.part(rest) if rest else '')

    def gap(self, s, after=False):
        edge = s[-1] if after else s[0]
        return s if HAN.match(edge) else (s + ' ' if after else ' ' + s)

    def full(self, en, parent_en=None, parent_zh=None):
        title, notes = split(en)
        zh = self.title(title)
        if not zh and parent_zh and fold(split(parent_en)[0]) == fold(title):
            zh = split(parent_zh)[0]
        if not zh:
            self.missing[title] += 1
        text = (zh or title) + ''.join('（%s）' % self.note(n) for n in notes)
        return text, bool(zh)


# readings that the dictionary gets wrong
pypinyin.load_phrases_dict({word: [[x] for x in reading.split()] for word, reading in {
    '英雄传说': 'yīng xióng chuán shuō', '群雄传说': 'qún xióng chuán shuō', '英雄传送门': 'yīng xióng chuán sòng mén',
    '多重': 'duō chóng', '重混': 'chóng hùn', '重放': 'chóng fàng', '七重天': 'qī chóng tiān', '弹跳': 'tán tiào',
    '悠长': 'yōu cháng', '急行': 'jí xíng', '武藏': 'wǔ zàng', '颤悠': 'chàn yōu', '龟甲': 'guī jiǎ',
}.items()})
# characters that people read either way
EITHER = {'骰': ('tou', 'shai'), '角': ('jiao', 'jue'), '血': ('xue', 'xie'), '伽': ('ga', 'jia')}


def syllables(run, other=False):
    result = pypinyin.lazy_pinyin(run)
    if other:
        result = [next(x for x in EITHER[c] if x != r) if c in EITHER and r in EITHER[c] else r for c, r in zip(run, result)]
    return result


def spell(text, write):
    """replace the Chinese characters in a name"""
    text = re.sub('[\u3400-\u9fff]+', lambda m: write(m[0]), text)
    return re.sub(r'\s+', ' ', text.translate(str.maketrans('（），；？·！“”', '(),;? !""'))).replace('(', ' (').replace('  ', ' ').strip()


def pinyin(text):
    """Hejindantou 1 ..., so that typing the pinyin finds a game"""
    return spell(text, lambda run: ''.join(syllables(run)).capitalize())


def initials(text):
    """hjdt 1, and what else people may type for the title"""
    text = text.split('（')[0]
    if not HAN.search(text):
        return ''
    result = [spell(text, lambda run: ''.join(x[0] for x in syllables(run)))]
    if any(c in text for c in EITHER):
        for write in (lambda run: ''.join(x[0] for x in syllables(run, True)), lambda run: ''.join(syllables(run, True))):
            if spell(text, write) not in result:
                result.append(spell(text, write))
    return ' / '.join(result)


def main(old_xml, new_xml):
    old, new = read_xml(old_xml), read_xml(new_xml)
    base = {}
    for line in open(os.path.join(HERE, 'names_base.lst'), encoding='utf-8-sig'):
        fields = line.rstrip('\r\n').split('\t')
        if len(fields) > 1 and fields[0] not in base:
            base[fields[0]] = fields[1].strip()
    names = Names(old, base)
    names.add(os.path.join(HERE, 'names_more.txt'))
    fixes = [line.rstrip('\n').split(' => ') for line in open(os.path.join(HERE, 'names_fix.txt'), encoding='utf-8')
             if ' => ' in line and not line.startswith('#')]
    out, done = [], 0
    for short, (en, parent) in new.items():
        parent_en = new[parent][0] if parent in new else None
        parent_zh = names.full(parent_en)[0] if parent_en else None
        title, notes = split(en)
        # the player's own title for this very set, unless the set changed
        if short in base and short in old and fold(split(old[short][0])[0]) == fold(title) and HAN.search(base[short]) \
                and not re.match(r"Player's Edge|Montana Choice", en):
            zh_title = split(base[short])[0]
            zh, ok = zh_title + ''.join('（%s）' % names.note(n) for n in notes), True
        else:
            zh, ok = names.full(en, parent_en, parent_zh)
        done += ok
        if ok:                                  # the English that is left in a title
            zh_title, more = re.fullmatch(r'([^（]*)(.*)', zh).groups()
            if re.search('[A-Za-z]{2}', zh_title):
                for a, b in fixes:
                    zh_title = zh_title.replace(a, b)
                zh_title = re.sub(r'\((?=[^()]*）)', '（', zh_title)
            zh = zh_title.replace(' （', '（') + more
        if zh != en:
            out.append('\t'.join(filter(None, (short, zh, pinyin(zh), initials(zh)))) + '\n')
    sys.stdout.buffer.write('\ufeff'.encode() + ''.join(sorted(out)).encode())
    print('%d of %d systems have a Chinese title, %d lines' % (done, len(new), len(out)), file=sys.stderr)
    return names, new


if __name__ == '__main__':
    names, new = main(*sys.argv[1:3])
    if sys.argv[3:]:                            # the titles that are missing
        with open(sys.argv[3], 'w', encoding='utf-8') as f:
            f.writelines('%d\t%s\n' % (n, en) for en, n in names.missing.most_common())
