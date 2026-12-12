import { useState } from 'react';
import { candidateStyles, styleCategories } from './CandidatePreview';
import { SettingDisclosure, SettingRow, SettingsGroup } from './components';
import type { CandidateStyle, Settings, StyleShuffle } from './types';
import { candidateStyleIds } from './types';

// 随机风格: the candidate window takes turns with the chosen styles. The
// native window (CandidateWindow::apply_shuffle) turns only as it appears,
// never while typing; timed turns land on the same style in every program.

const frequencies: { value: StyleShuffle; label: string }[] = [
  { value: 'off', label: '关闭' },
  { value: 'each', label: '每次出现' },
  { value: '5m', label: '5 分钟' },
  { value: '30m', label: '30 分钟' },
  { value: '1h', label: '1 小时' },
  { value: '1d', label: '每天' },
];
const describe: Record<StyleShuffle, string> = {
  off: '不轮换，一直用上面选中的风格。',
  each: '候选窗口每出现一次就换一款，同一款不会连着出现。',
  '5m': '每 5 分钟换一款；所有程序里同时换成同一款。',
  '30m': '每 30 分钟换一款；所有程序里同时换成同一款。',
  '1h': '每小时换一款；所有程序里同时换成同一款。',
  '1d': '每天零点换一款；所有程序里同时换成同一款。',
};
// Turning the shuffle on with fewer than two styles chosen starts it with the game styles.
const startingPool: CandidateStyle[] = candidateStyles.filter(item => item.category === 'game').map(item => item.value);
const ordered = (styles: Iterable<CandidateStyle>) => {
  const chosen = new Set(styles);
  return candidateStyleIds.filter(id => chosen.has(id));
};

export function StyleShuffleSettings({ settings, saving, saveSettings }: { settings: Settings; saving: boolean; saveSettings: (settings: Settings) => Promise<unknown> }) {
  const [open, setOpen] = useState(false);
  const pool = settings.styleShufflePool;
  const save = (styleShuffle: StyleShuffle, styleShufflePool: CandidateStyle[]) =>
    void saveSettings({ ...settings, styleShuffle, styleShufflePool });
  const choose = (next: StyleShuffle) => {
    const starting = next !== 'off' && pool.length < 2;
    save(next, starting ? startingPool : pool);
    if (starting) setOpen(true);
  };
  const toggle = (style: CandidateStyle) => {
    const chosen = new Set(pool);
    if (chosen.has(style)) chosen.delete(style); else chosen.add(style);
    save(settings.styleShuffle, ordered(chosen));
  };
  const toggleCategory = (styles: CandidateStyle[], all: boolean) => {
    const chosen = new Set(pool);
    for (const style of styles) if (all) chosen.add(style); else chosen.delete(style);
    save(settings.styleShuffle, ordered(chosen));
  };
  const off = settings.styleShuffle === 'off';
  return <SettingsGroup id="group-shuffle" title="随机风格"
    description="候选窗口在选中的几款风格之间轮换。只在候选窗口出现时换，打字中途不会变。关闭后使用上面选中的风格。">
    <SettingRow title="换风格的频率" description={describe[settings.styleShuffle]}>
      <div className="segmented" role="radiogroup" aria-label="随机换风格的频率">{frequencies.map(item =>
        <label key={item.value} className={settings.styleShuffle === item.value ? 'active' : undefined}>
          <input type="radio" name="style-shuffle" value={item.value} checked={settings.styleShuffle === item.value} disabled={saving}
            onChange={() => choose(item.value)} />{item.label}
        </label>)}
      </div>
    </SettingRow>
    <SettingDisclosure title="参与轮换的风格" open={open} onToggle={setOpen}
      description={pool.length < 2 ? (off ? '至少选两款才会轮换。' : '至少选两款才会轮换，现在用上面选中的风格。')
        : off ? '选好后，在上面选一个频率开始轮换。' : undefined}
      summary={pool.length ? `已选 ${pool.length} 款` : '未选择'}>
      <div className="fuzzy-groups shuffle-groups">{styleCategories.map(category => {
        const styles = candidateStyles.filter(item => item.category === category.value);
        const all = styles.every(item => pool.includes(item.value));
        return <div key={category.value} className="fuzzy-group" role="group" aria-label={`参与轮换的${category.name}风格`}>
          <span className="fuzzy-label">{category.name}</span>
          {styles.map(item => <button key={item.value} type="button" className="fuzzy-chip" aria-pressed={pool.includes(item.value)}
            disabled={saving} onClick={() => toggle(item.value)}>{item.name}</button>)}
          <button type="button" className="text-button shuffle-all" disabled={saving}
            onClick={() => toggleCategory(styles.map(item => item.value), !all)}>{all ? '全不选' : '全选'}</button>
        </div>;
      })}</div>
    </SettingDisclosure>
  </SettingsGroup>;
}
