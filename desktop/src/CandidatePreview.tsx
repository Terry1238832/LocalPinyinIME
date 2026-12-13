import { useLayoutEffect, useRef, useState } from 'react';
import type { CSSProperties, KeyboardEvent, ReactNode } from 'react';
import { Icon } from './icons';
import type { CandidateStyle } from './types';

// The candidate window on the Appearance page. Each style renders its own
// structure (as the native painters in src/ime/candidate_styles do); all of
// them share the measuring, paging and keyboard rules below, which mirror the
// native layout so the preview pages exactly like the IME.

type Page = { start: number; end: number };
export type FlowForm = 'compact' | 'balanced' | 'expanded';
// Adaptive Flow's drop, in the candidate row: its insets, where the row's
// items sit (for the white copy of the text inside it) and how each edge
// moves this time.
type Drop = { left: number; top: number; right: number; bottom: number; inkLeft: number; inkTop: number; inkWidth: number;
  timing: { left: string; top: string; right: string; bottom: string } };

// As adaptive_flow.cpp moves its drop: the edges moving the way it travels
// run ahead, a little past and back; the others follow later.
const dropLead = '240ms cubic-bezier(.3, 1.45, .55, 1)';
const dropTrail = '400ms cubic-bezier(.7, 0, .3, 1) 60ms';
function dropTiming(from: Drop | null, to: Omit<Drop, 'timing'>) {
  const all = { left: dropLead, top: dropLead, right: dropLead, bottom: dropLead };
  if (!from) return all;
  // Centers in the row, from the insets (left/right and top/bottom).
  const travelX = (to.left - to.right) - (from.left - from.right);
  const travelY = (to.top - to.bottom) - (from.top - from.bottom);
  if (Math.abs(travelX) >= Math.abs(travelY) && Math.abs(travelX) > 1)
    return { ...all, left: travelX > 0 ? dropTrail : dropLead, right: travelX > 0 ? dropLead : dropTrail };
  if (Math.abs(travelY) > 1) return { ...all, top: travelY > 0 ? dropTrail : dropLead, bottom: travelY > 0 ? dropLead : dropTrail };
  return all;
}

// Classic styles refine the familiar candidate bar; creative ones borrow a
// whole object (a letter, a line map, a terminal, a sign) for the window.
export type StyleCategory = 'classic' | 'creative' | 'game';
export const styleCategories: { value: StyleCategory; name: string; description: string }[] = [
  { value: 'classic', name: '经典', description: '熟悉的横向候选条，各有一种表达当前候选的方式。' },
  { value: 'creative', name: '创意', description: '把候选框做成一件别的东西：信笺、线路图、终端、霓虹招牌。输入规则不变。' },
  { value: 'game', name: '游戏', description: '借游戏界面的风格画候选框：广播屏、物品栏、牌桌、战术背包……只借风格，不用任何游戏的名字和标志。输入规则不变。' },
];

export const candidateStyles: { value: CandidateStyle; category: StyleCategory; name: string; english: string; description: string }[] = [
  { value: 'rail', category: 'classic', name: '光标轨道', english: 'Cursor Rail', description: '候选排在一条轨道上，焦点线随指针滑动；紧凑精准，适合高频输入。' },
  { value: 'type', category: 'classic', name: '现代活字', english: 'Modern Type', description: '让汉字做主角：字号、字重和一道朱红短线区分主次，没有按钮感。' },
  { value: 'glass', category: 'classic', name: '悬浮晶体', english: 'Floating Glass', description: '分层的悬浮面板，当前候选是一枚陶瓷质感的实体键帽。' },
  { value: 'flow', category: 'classic', name: '自适应流体', english: 'Adaptive Flow', description: '当前候选是一滴流动的液体：换候选时拉长、收腰、再聚拢流过去；窗口按候选长短在紧凑、平衡、展开三种形态间切换。' },
  { value: 'capsule', category: 'classic', name: '胶囊', english: 'Capsule', description: '整个窗口是一条圆角长条：拼音在左，候选随后，当前候选是一枚实心胶囊。窗口最矮。' },
  { value: 'column', category: 'classic', name: '竖排列表', english: 'Column List', description: '候选一行一个，像菜单一样从上往下读；长词和整句都能完整显示。' },
  { value: 'flap', category: 'classic', name: '翻牌', english: 'Split-Flap', description: '机场航班牌：每个字一块翻页牌，当前候选是一排琥珀色牌；候选变化时，变了的字一块接一块翻过来。' },
  { value: 'marker', category: 'classic', name: '荧光笔', english: 'Highlighter', description: '一张笔记纸：当前候选被荧光笔划上一道，笔触跟着指针走，换词时重新划一笔。' },
  { value: 'letter', category: 'creative', name: '信笺', english: 'Letter', description: '一页朱丝栏信笺：候选竖着写，从右往左排，楷书。当前候选在最右一行，大一号、墨色最浓，序号盖一枚朱印。' },
  { value: 'metro', category: 'creative', name: '地铁', english: 'Metro', description: '一张地铁线路图：拼音是线路牌，候选是沿线的车站。列车停在当前候选，开过的一段变灰；还有下一页时线路继续延伸，最后一页到终点站。' },
  { value: 'term', category: 'creative', name: '终端', english: 'Terminal', description: '一个命令行：提示符加拼音和块状光标，候选是编号菜单，当前候选反白。深色是绿色荧光屏和扫描线，浅色是带齿孔的绿条打印纸。' },
  { value: 'neon', category: 'creative', name: '霓虹', english: 'Neon', description: '砖墙上的霓虹招牌：只有当前候选亮着，光晕洒在墙上；换词时它慢慢亮起来，不闪烁。指针下的候选亮一半。' },
  { value: 'channel', category: 'game', name: '频道接管', english: 'Channel Takeover', description: '黑底广播屏：蓝色顶栏滚着拼音，候选一行一个、带编码；左边一圈 16 格的环随输入点亮，满一圈换个颜色接着转，连线指向当前候选。' },
  { value: 'craft', category: 'game', name: '字块合成', english: 'Wordcraft', description: '灰色像素物品栏：拼音字母落进左边的 3×3 合成格，箭头指向候选；候选是一格格物品槽，当前那格套着白框。' },
  { value: 'tape', category: 'game', name: '霓虹录像带', english: 'Neon Tape', description: '录像带封套：荧光黄的拼音标签，黑框候选像一排按键；底部是转动的磁带轮、时间码和 REC 灯。' },
  { value: 'prime', category: 'game', name: '黄金时段', english: 'Prime Time', description: '直播综艺条：红色斜签上是拼音，候选是白色胶囊，当前候选反黑；底部记本局奖金和金库进度。' },
  { value: 'ransom', category: 'game', name: '剪报宣言', english: 'Ransom Cut', description: '红黑撞色的剪报：拼音和候选像从报纸上剪下的字条，歪歪地贴上去；当前候选是一张白纸条。' },
  { value: 'turf', category: 'game', name: '泼墨涂地', english: 'Ink Turf', description: '紫色底上泼一道荧光墨：当前候选被墨团包住，往下滴；底部是留下和擦掉的地盘条，攒满放大招。' },
  { value: 'cards', category: 'game', name: '千面牌局', english: 'Wild Hand', description: '绿色牌桌：候选是一张张手牌，当前那张抬起来；底部是筹码 × 倍率的计分。' },
  { value: 'field', category: 'game', name: '基建终端', english: 'Field Terminal', description: '工业终端：拼音是黄色标签，候选是带编号的模块；下面的传送带载着最近敲的字母。' },
  { value: 'loot', category: 'game', name: '战术背包', english: 'Loot Grid', description: '背包格子界面：每个候选标出它占几格，当前候选被橙色锁定框框住；底部是背包容量。' },
  { value: 'crosshair', category: 'game', name: '准星回合', english: 'Crosshair', description: '十字准星套住当前候选，打字越快准星散得越开；底部的爆头率是本条选首选的比例。' },
  { value: 'festival', category: 'game', name: '嘉年华连击', english: 'Festival Chain', description: '赛车节的连击条：候选是斜切的牌，当前候选一道粉橙渐变；连着选词叠倍率。' },
  { value: 'ring', category: 'game', name: '通讯轮盘', english: 'Commo Ring', description: '圆形通讯轮盘：五个候选绕圆排开，青色扇区转向当前候选，圆心是拼音；旁边的卡片记着键速。' },
  { value: 'hit', category: 'game', name: '命中确认', english: 'Hit Confirm', description: '黑色战绩板：候选一行一个，当前行反白；连续选首选攒连杀，3、5、7 连有奖励，军衔慢慢升。' },
  { value: 'hack', category: 'game', name: '骇入模式', english: 'Null Access', description: '黑客终端：候选像正在扫描的代码，当前候选是品红框里撕开的故障字；底部是上传进度和节点数。' },
];

// Game styles (src/ime/candidate_styles/game_*.cpp): five candidates a page,
// shown at rest; their readouts start from zero, as the window does on the
// first key of a message.
const gameStyles = new Set<CandidateStyle>(['channel', 'craft', 'tape', 'prime', 'ransom', 'turf', 'cards', 'field', 'loot', 'crosshair', 'festival', 'ring', 'hit', 'hack']);
export const isGameStyle = (style: CandidateStyle) => gameStyles.has(style);
const gamePerPage = 5;
// The words at the top beside the pinyin (a word before the page, such as
// ROUND, is drawn by game-styles.css), and the readouts along the foot.
const gameHead: Partial<Record<CandidateStyle, string[]>> = {
  channel: ['解析中', 'PARSING'], craft: ['合成 3×3'], tape: ['TAPE-03 · SP'], prime: ['LIVE'],
  field: ['MODULE · IME-08'], loot: ['选中占格 · 放得下'], crosshair: ['数字键 = 武器槽'],
};
type FootPart = string | [string, string] | null;
const gameFoot: Partial<Record<CandidateStyle, FootPart[]>> = {
  channel: [['KPM', '000'], ['本条', '0字'], ['撤回', '0'], ['第', '001条']],
  craft: ['0', null, '0 / 12', ['本条', '0 字']],
  tape: ['◎', null, '◎', 'TC 00:00:00', 'REC'],
  prime: [['本局', '$0'], ['金库', ''], null, '0%', '本候选由「你的品牌」冠名'],
  ransom: [['宣言', 'No.001'], '已拼贴', null, '0 字'],
  turf: ['本条', null, '留 0 · 擦 0', ['大招', '0/30']],
  cards: ['10', '×', '1', '= 10', '$ 0'],
  field: ['产线', null, ['库存', '0'], ['出货', '#1']],
  loot: ['背包', null, '0/28 格', 'Enter = 撤离'],
  crosshair: [['爆头率', '0%'], null, ['散布', '稳'], '0 键/分'],
  festival: ['待命', '×1', '0', null],
  ring: ['风速', '0', '键/分 · 近 10 秒', ['已标记', '0'], ['扇区', 'B']],
  hit: [['连杀', '0'], '3', '5', '7', ['军衔', '1'], null],
  hack: ['UPLOAD', null, '0%', ['节点', '0'], ['痕迹', '0']],
};
const codePoint = (word: string) => 'U+' + (word.codePointAt(0) ?? 0).toString(16).toUpperCase();

// What the preview shows: a fixed input, as the IME would list it.
export const previewSample = {
  pinyin: "sui'bian",
  words: ['随便', '岁', '随', '碎', '虽', '遂', '穗', '隋', '髓', '祟', '燧', '邃'],
};

// The same thresholds as decide_candidate_flow_form
// (src/ime/candidate_styles/adaptive_flow.cpp): a form is entered on a clear
// signal and kept on a weaker one.
export function decideFlowForm(fontPx: number, longest: number, median: number, innerMax: number, previous: FlowForm | null): FlowForm {
  const em = Math.max(1, fontPx);
  const inner = Math.max(1, innerMax);
  const spread = longest / Math.max(1, median);
  const longEnter = Math.max(9 * em, 0.42 * inner);
  const longStay = Math.max(7 * em, 0.33 * inner);
  if (longest >= longEnter || (previous === 'expanded' && longest >= longStay)) return 'expanded';
  const compact = previous === 'compact' ? longest <= 4.2 * em && spread <= 4 : longest <= 3.2 * em && spread <= 2.6;
  return compact ? 'compact' : 'balanced';
}

// Greedy pages, as candidate_layout::paginate: from each page's first item
// add items while the row fits; the first slot is the current choice.
function paginate(count: number, available: number, gap: number, width: (index: number, first: boolean) => number,
  leadOnOwnRow = false, maxPerPage = 9): Page[] {
  const pages: Page[] = [];
  for (let start = 0; start < count;) {
    let end = start + 1;
    let used = leadOnOwnRow ? 0 : Math.min(available, width(start, true));
    let empty = leadOnOwnRow;
    for (; end < count && end - start < maxPerPage; ++end) {
      const next = used + (empty ? 0 : gap) + Math.min(available, width(end, false));
      if (next > available) break;
      used = next;
      empty = false;
    }
    pages.push({ start, end });
    start = end;
  }
  return pages.length ? pages : [{ start: 0, end: 0 }];
}

// Split-Flap's tiles, as split_flap.cpp makes them: one per full-width
// character, one per run of Latin letters, digits and ASCII marks; a space is
// a wider gap before the next tile, not a blank tile.
type FlapPiece = { text: string; run: boolean; spaced: boolean };
function flapPieces(word: string): FlapPiece[] {
  const pieces: FlapPiece[] = [];
  let space = false;
  for (const character of Array.from(word)) {
    if (/^[ \t 　]$/.test(character)) { space = pieces.length > 0; continue; }
    const code = character.codePointAt(0) ?? 0;
    const run = (code > 0x20 && code < 0x7f) || (code >= 0xc0 && code <= 0x24f && code !== 0xd7 && code !== 0xf7);
    const last = pieces[pieces.length - 1];
    if (run && !space && last?.run) { last.text += character; continue; }
    pieces.push({ text: character, run, spaced: space });
    space = false;
  }
  return pieces.length ? pieces : [{ text: word, run: false, spaced: false }];
}

const expandedRows = 5;
// Column List: kRowsPerPage in src/ime/candidate_styles/column_list.cpp.
const columnRows = 6;

// Pinyin as the candidate window shows it: syllables, lighter separators,
// caret. Long pinyin keeps its end (where typing happens) in view.
function PinyinRow({ text }: { text: string }) {
  const parts = text.split("'");
  return <div className="ime-preview-pinyin">
    <span className="ime-pinyin-run">
      {parts.map((part, index) => <span key={index}>{index > 0 && <span className="ime-separator">'</span>}{part}</span>)}
      <span className="ime-caret" aria-hidden="true" />
    </span>
  </div>;
}

type Props = {
  candidateStyle: CandidateStyle;
  words: string[];
  pinyin: string;
  fontSize: number;
};

export function CandidatePreview({ candidateStyle: style, words, pinyin, fontSize }: Props) {
  const label = '候选预览';
  const popup = useRef<HTMLDivElement>(null);
  const row = useRef<HTMLDivElement>(null);
  const measurements = useRef<HTMLDivElement>(null);
  const focusMeasurements = useRef<HTMLDivElement>(null);
  const formMemory = useRef<FlowForm | null>(null);
  const [pages, setPages] = useState<Page[]>([{ start: 0, end: 1 }]);
  const [page, setPage] = useState(0);
  const [form, setForm] = useState<FlowForm>('balanced');
  const [hovered, setHovered] = useState<number | null>(null);
  const [marker, setMarker] = useState<{ left: number; width: number; top?: number; height?: number } | null>(null);
  const [drop, setDrop] = useState<Drop | null>(null);
  const [sloshes, setSloshes] = useState(0);
  const lastDrop = useRef<{ key: string; drop: Drop } | null>(null);
  const [ticks, setTicks] = useState<number[]>([]);
  const listKey = JSON.stringify(words);

  useLayoutEffect(() => {
    const update = () => {
      const panel = popup.current, line = row.current, list = measurements.current, focusList = focusMeasurements.current;
      if (!panel || !line || !list || !focusList) return;
      if (!words.length) {
        setPages(current => current.length === 1 && current[0].end === 0 ? current : [{ start: 0, end: 0 }]);
        return;
      }
      const gap = parseFloat(getComputedStyle(list).columnGap) || 0;
      const widths = Array.from(list.children, child => child.getBoundingClientRect().width);
      const focusWidths = Array.from(focusList.children, child => child.getBoundingClientRect().width);
      const textWidths = Array.from(list.children, child => child.querySelector('.candidate-word')?.getBoundingClientRect().width ?? 0);
      // The popup sizes to its content like the native window, so its widest
      // row comes from the stage around it, not from the popup itself.
      const stage = panel.parentElement;
      const items = line.querySelector<HTMLElement>('.paged-candidate-items');
      let available = items?.clientWidth || line.clientWidth;
      // Adaptive Flow decides against the nominal 720 px popup, as the IME
      // does, whatever width its current form allows.
      let nominal = available;
      if (stage && items) {
        const stageStyle = getComputedStyle(stage);
        const inner = stage.clientWidth - parseFloat(stageStyle.paddingLeft) - parseFloat(stageStyle.paddingRight);
        const cap = parseFloat(getComputedStyle(panel).getPropertyValue('--popup-max')) || inner;
        const chrome = panel.offsetWidth - items.clientWidth;
        available = Math.min(inner, cap) - chrome;
        nominal = Math.min(inner, 720) - chrome;
      }
      available = Math.max(1, available);
      let next: Page[];
      if (style === 'flow') {
        const sorted = [...textWidths].sort((a, b) => a - b);
        const chosen = decideFlowForm(fontSize, sorted[sorted.length - 1], sorted[Math.floor(sorted.length / 2)], Math.max(1, nominal), formMemory.current);
        formMemory.current = chosen;
        setForm(chosen);
        if (chosen === 'compact') next = paginate(widths.length, available, gap, (index, first) => widths[index] + (first ? 4 : 0));
        else if (chosen === 'balanced') next = paginate(widths.length, available, gap, index => widths[index], true);
        else next = paginate(widths.length, Infinity, 0, () => 0, false, expandedRows);
      } else if (style === 'column') {
        next = paginate(widths.length, Infinity, 0, () => 0, false, columnRows);
      } else if (style === 'channel' || style === 'hit' || style === 'ring') {
        next = paginate(widths.length, Infinity, 0, () => 0, false, gamePerPage);
      } else if (gameStyles.has(style)) {
        next = paginate(widths.length, available, gap, (index, first) => first ? focusWidths[index] : widths[index], false, gamePerPage);
      } else {
        // Each page starts with the current choice, set in its own size.
        next = paginate(widths.length, available, gap, (index, first) => first ? focusWidths[index] : widths[index]);
      }
      setPages(current => JSON.stringify(current) === JSON.stringify(next) ? current : next);
      setPage(current => Math.min(current, next.length - 1));
    };
    setPage(0);
    update();
    const observer = new ResizeObserver(update);
    if (row.current) observer.observe(row.current);
    if (measurements.current) observer.observe(measurements.current);
    const stage = popup.current?.parentElement;
    if (stage) observer.observe(stage);
    return () => observer.disconnect();
  }, [listKey, fontSize, style]);

  const currentPage = Math.min(page, pages.length - 1);
  const visible = pages[currentPage];
  const shown = words.slice(visible.start, visible.end);
  const paging = pages.length > 1;
  const game = gameStyles.has(style);
  const arrangement = style === 'column' || style === 'channel' || style === 'hit' ? 'column' : style === 'ring' ? 'ring'
    : style !== 'flow' || form === 'compact' ? 'row' : form === 'balanced' ? 'focus-row' : 'column';
  // Column List keeps the fullest page's height while paging.
  const rows = Math.max(1, ...pages.map(item => item.end - item.start));

  // Cursor Rail's focus line, Modern Type's short rule and the Highlighter's
  // stroke rest on the current choice and move to the candidate under the pointer.
  useLayoutEffect(() => {
    const line = row.current;
    if ((style !== 'rail' && style !== 'type' && style !== 'marker') || !line || !shown.length) { setMarker(null); return; }
    const item = line.querySelector<HTMLElement>(`[data-slot="${hovered ?? 0}"]`) ?? line.querySelector<HTMLElement>('[data-slot="0"]');
    const word = item?.querySelector<HTMLElement>('.candidate-word');
    const number = item?.querySelector<HTMLElement>('.candidate-number');
    if (!item || !word || !number) { setMarker(null); return; }
    const origin = line.getBoundingClientRect().left;
    const wordBox = word.getBoundingClientRect();
    if (style === 'rail') {
      // A fine tick between neighboring candidates, like a scale's graduations.
      const boxes = Array.from(line.querySelectorAll<HTMLElement>('.paged-candidate-items [data-slot]'), element => element.getBoundingClientRect());
      const next = boxes.slice(1).map((box, index) => Math.round((boxes[index].right + box.left) / 2 - origin));
      setTicks(current => JSON.stringify(current) === JSON.stringify(next) ? current : next);
      const left = number.getBoundingClientRect().left - origin;
      setMarker({ left, width: Math.min(wordBox.right, item.getBoundingClientRect().right) - origin - left });
    } else if (style === 'marker') {
      // Over the whole word, glyph tops included, from just before it to a
      // little past its end, slightly low: as highlighter.cpp places it. The
      // box is skewed about its middle (candidate-styles.css), so these are
      // the chisel ends' midpoints and both ends stay clear of the number.
      const size = parseFloat(getComputedStyle(word).fontSize);
      const center = (wordBox.top + wordBox.bottom) / 2 - line.getBoundingClientRect().top;
      setMarker({ left: wordBox.left - origin - size * 0.05, width: wordBox.width + size * 0.21,
        top: center - size * 0.56, height: size * 1.16 });
    } else {
      const size = parseFloat(getComputedStyle(word).fontSize);
      setMarker({ left: wordBox.left - origin, width: Math.min(wordBox.width, Math.max(14, size)) });
    }
  }, [hovered, currentPage, listKey, fontSize, style, pages]);

  // Adaptive Flow's drop rests on the current choice, hugging its text, and
  // in Compact and Expanded flows to the candidate under the pointer. A new
  // page or list pours it in from its left end.
  const dropKey = `${listKey}:${currentPage}:${form}`;
  useLayoutEffect(() => {
    const line = row.current;
    const items = line?.querySelector<HTMLElement>('.paged-candidate-items');
    if (style !== 'flow' || !line || !items || !shown.length) { setDrop(null); lastDrop.current = null; return; }
    const slot = form !== 'balanced' && hovered !== null ? hovered : 0;
    const item = items.querySelector<HTMLElement>(`[data-slot="${slot}"]`);
    const word = item?.querySelector<HTMLElement>('.candidate-word');
    const number = item?.querySelector<HTMLElement>('.candidate-number');
    if (!item || !word || !number) { setDrop(null); return; }
    const base = line.getBoundingClientRect();
    const box = item.getBoundingClientRect();
    const text = document.createRange();
    text.selectNodeContents(word);
    const lead = number.getBoundingClientRect().left - box.left;
    const right = Math.min(box.right, Math.max(text.getBoundingClientRect().right + lead + 2, box.left + box.height * 1.5));
    const rest = { left: box.left - base.left, top: box.top - base.top, right: base.right - right, bottom: base.bottom - box.bottom,
      inkLeft: items.offsetLeft - (box.left - base.left), inkTop: items.offsetTop - (box.top - base.top), inkWidth: items.offsetWidth };
    const previous = lastDrop.current?.key === dropKey ? lastDrop.current.drop : null;
    const next = { ...rest, timing: dropTiming(previous, rest) };
    if (previous && ['left', 'top', 'right', 'bottom'].every(edge =>
      Math.abs(previous[edge as 'left'] - next[edge as 'left']) < 0.5)) return;
    lastDrop.current = { key: dropKey, drop: next };
    setSloshes(count => count + 1);
    if (previous) { setDrop(next); return; }
    // Poured in: first a round drop at the left end, then the full length.
    const height = box.height;
    setDrop({ ...next, right: base.right - (box.left + height), timing: { ...next.timing, right: '0s' } });
    // Not cancelled on a re-run: the next run sees the full drop as current.
    requestAnimationFrame(() => setDrop(current => current && lastDrop.current?.drop === next
      ? { ...next, timing: { ...next.timing, right: '340ms cubic-bezier(.3, 1.35, .5, 1)' } } : current));
  }, [hovered, currentPage, listKey, fontSize, style, pages, form]);

  const move = (direction: number) => {
    setPage(current => Math.max(0, Math.min(pages.length - 1, current + direction)));
  };
  const handleKeys = (event: KeyboardEvent<HTMLDivElement>) => {
    if (event.altKey || event.ctrlKey || event.metaKey || event.shiftKey || !words.length) return;
    if (event.key === 'ArrowLeft' || event.key === 'ArrowRight') {
      event.preventDefault();
      move(event.key === 'ArrowLeft' ? -1 : 1);
    }
  };

  // Split-Flap: where each slot's tiles start along the row, so the tiles
  // turn over one after another from the left.
  const tileStarts = shown.reduce<number[]>((starts, word, index) =>
    [...starts, index ? starts[index - 1] + flapPieces(shown[index - 1]).length : 0], []);
  // Adaptive Flow: where the current choice is while the drop is away.
  const traced = (slot: number) => style === 'flow' && form !== 'balanced' && slot === 0 && hovered !== null && hovered !== 0;
  const candidate = (word: string, slot: number, focus: boolean, extra?: ReactNode, measure = false) =>
    <span className={`preview-candidate ${focus ? 'focus' : 'chip'}${style === 'marker' && !measure && slot === (hovered ?? 0) ? ' marked' : ''}${!measure && traced(slot) ? ' traced' : ''}`}
      key={`${word}-${slot}`} title={word} data-slot={measure ? undefined : slot}
      style={style === 'flow' ? { '--slot': slot } as CSSProperties : undefined}
      onMouseEnter={measure ? undefined : () => setHovered(slot)}
      onMouseLeave={measure ? undefined : () => setHovered(current => current === slot ? null : current)}>
      <span className="candidate-number">{slot + 1}</span>
      <span className="candidate-word">{style === 'flap'
        ? flapPieces(word).map((piece, index) => <span key={index}
            className={`flap-tile${piece.run ? ' run' : ''}${piece.spaced ? ' spaced' : ''}`}
            style={measure ? undefined : { animationDelay: `${((tileStarts[slot] ?? 0) + index) * 16}ms` }}>{piece.text}</span>)
        : word}</span>
      {(style === 'channel' || style === 'hack') && <span className="game-code" aria-hidden="true">{codePoint(word)}</span>}
      {extra}
    </span>;
  const hint = <span className="focus-hint" aria-hidden="true">空格</span>;

  // `copy`: the same candidates, passive, for the white text inside the drop.
  const items = (copy = false): ReactNode => {
    if (style === 'flow' && form === 'balanced')
      return <>{candidate(shown[0], 0, true, hint, copy)}{shown.length > 1 && <div className="palette-chips">{shown.slice(1).map((word, index) => candidate(word, index + 1, false, undefined, copy))}</div>}</>;
    if (style === 'flow' && form === 'expanded')
      return shown.map((word, index) => candidate(word, index, index === 0, index === 0 ? hint : undefined, copy));
    return shown.map((word, index) => candidate(word, index, index === 0, undefined, copy));
  };
  const body = items();

  const pager = <div className="candidate-pager" hidden={!paging}>
    <button type="button" aria-label={`${label}上一页`} disabled={currentPage === 0} onClick={() => move(-1)}><Icon name="chevron" size={13} className="page-chevron-left" /></button>
    <span className="candidate-page-slot">
      {/* Up to three pages read as dots (the current one a short accent bar),
          like the native window; the "n/m" text stays for assistive tech. */}
      {pages.length <= 3 && !game && <span className="page-dots" aria-hidden="true">{pages.map((_, index) => <i key={index} className={index === currentPage ? 'on' : undefined} />)}</span>}
      <span className={`candidate-page-status${pages.length <= 3 && !game ? ' visually-hidden' : ''}`} aria-label={`${label}页码`}>{`${currentPage + 1}/${pages.length}`}</span>
    </span>
    <button type="button" aria-label={`${label}下一页`} disabled={currentPage + 1 === pages.length} onClick={() => move(1)}><Icon name="chevron" size={13} /></button>
  </div>;

  return <div className="ime-preview" ref={popup} data-cand-style={style} data-game={game ? '' : undefined} data-arrangement={arrangement} data-form={style === 'flow' ? form : undefined}>
    <div className="paged-candidates candidate-preview" aria-label={label} aria-live="polite" style={{ fontSize: `${fontSize}px` }}>
      <div className="palette-query">
        {style === 'flow' && <span className="palette-mark" aria-hidden="true" />}
        {style === 'type' && <span className="type-mark" aria-hidden="true" />}
        <PinyinRow text={pinyin} />
        {style === 'capsule' && <span className="capsule-divider" aria-hidden="true" />}
        {gameHead[style]?.map(text => <span key={text} className="game-head" aria-hidden="true">{text}</span>)}
        {style === 'ring' && <strong className="ring-word" aria-hidden="true">{shown[hovered ?? 0] ?? ''}</strong>}
        <div className="candidate-page-controls" hidden={!words.length}>
          {pager}
          <span className="candidate-gear" aria-hidden="true"><Icon name="gear" size={15} /></span>
        </div>
      </div>
      {/* data-more: Metro's line runs on toward the next page. */}
      <div className="paged-candidate-row" ref={row} tabIndex={words.length ? 0 : undefined} role="group" aria-label={`${label}，左右箭头翻页`} onKeyDown={handleKeys}
        data-more={currentPage + 1 < pages.length ? '' : undefined}
        style={style === 'ring' ? { '--ring-slot': hovered ?? 0 } as CSSProperties : undefined}>
        <div className="paged-candidate-items" key={`${listKey}:${currentPage}:${style}:${form}`}
          style={style === 'column' ? { '--rows': rows } as CSSProperties : undefined}>{body}</div>
        {style === 'rail' && words.length > 0 && <span className="rail-line" aria-hidden="true" />}
        {style === 'rail' && words.length > 0 && ticks.map(left => <i key={left} className="rail-tick" aria-hidden="true" style={{ left }} />)}
        {drop && <span className="flow-drop" aria-hidden="true" key={dropKey}
          style={{ left: drop.left, top: drop.top, right: drop.right, bottom: drop.bottom,
            transition: `left ${drop.timing.left}, top ${drop.timing.top}, right ${drop.timing.right}, bottom ${drop.timing.bottom}` }}>
          <span className="flow-drop-ink" style={{ left: drop.inkLeft, top: drop.inkTop, width: drop.inkWidth,
            transition: `left ${drop.timing.left}, top ${drop.timing.top}` }}>{items(true)}</span>
          <i className="flow-sheen" key={sloshes} />
        </span>}
        {marker && <span className={style === 'rail' ? 'rail-marker' : style === 'marker' ? 'marker-stroke' : 'type-rule'} aria-hidden="true"
          key={style === 'marker' ? `${listKey}:${currentPage}` : undefined}
          style={{ left: marker.left, width: marker.width, top: marker.top, height: marker.height }} />}
      </div>
      {game && <GameFoot style={style} />}
      {style === 'channel' && <div className="channel-side" aria-hidden="true" style={{ '--lit': Math.min(16, Array.from(pinyin.replace(/'/g, '')).length) } as CSSProperties}><span>源 · 拼音</span><i className="channel-dial">{Array.from(pinyin.replace(/'/g, '')).length}</i><span>→ 载体 {shown.length}</span></div>}
      {style === 'rail' && paging && <div className="rail-track" aria-hidden="true"><i style={{ left: `${(currentPage * 100) / pages.length}%`, width: `${100 / pages.length}%` }} /></div>}
      <div className="candidate-measurements" ref={measurements} aria-hidden="true">{words.map((word, index) => candidate(word, index % 9, false, undefined, true))}</div>
      <div className="focus-measurements" ref={focusMeasurements} aria-hidden="true">{words.map((word, index) => candidate(word, 0, true, undefined, true))}</div>
    </div>
  </div>;
}

// The foot of a game style: labels, values and its meter, at rest.
function GameFoot({ style }: { style: CandidateStyle }) {
  return <div className="game-foot" aria-hidden="true">{(gameFoot[style] ?? []).map((part, index) =>
    part === null ? <i key={index} className="game-meter"><i /></i>
      : typeof part === 'string' ? <span key={index}>{part}</span>
      : <span key={index}><small>{part[0]}</small>{part[1]}</span>)}</div>;
}

// A miniature of a style for its card and the theme swatches: the same
// structure and palette as the real window, at thumbnail scale.
export function StyleThumbnail({ candidateStyle: style, tone }: { candidateStyle: CandidateStyle; tone?: 'light' | 'dark' }) {
  const words = ['你好', '拟好', '你'];
  const query = <span className="thumb-query">{style === 'flow' && <b className="thumb-mark" />}{style === 'type' && <b className="thumb-seal" />}ni'hao<i /></span>;
  // Adaptive Flow's drop is drawn mid-flow: a droplet still drawing away from it.
  const body = <span className={style === 'column' || style === 'channel' || style === 'hit' ? 'thumb-list' : 'thumb-row'}>{words.map((word, index) =>
    <span key={word} className={`thumb-word${index === 0 ? ' on' : ''}`}><small>{index + 1}</small>
      {style === 'flap' ? Array.from(word).map((character, tile) => <b key={tile} className="thumb-tile">{character}</b>)
        : style === 'marker' && index === 0 ? <i className="thumb-ink">{word}</i> : word}</span>)}
    {style === 'rail' && <span className="thumb-rail"><i /></span>}
  </span>;
  return <span className="style-thumb" data-cand-style={style} data-cand-tone={tone} data-game={gameStyles.has(style) ? '' : undefined} aria-hidden="true">
    <span className="thumb-panel">{query}{style === 'capsule' && <span className="thumb-divider" />}{body}{gameStyles.has(style) && <span className="thumb-foot"><i /></span>}</span>
  </span>;
}
