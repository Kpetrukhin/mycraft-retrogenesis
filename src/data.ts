export const BLOCK_COUNT = 70;
export const ITEM_COUNT = 91;

export function splitChar(s: string, sep: string): string[] {
  return s.split(sep);
}

export const BLOCK_NAMES: string[] = splitChar(
  '|Трава|Земля|Камень|Дуб|Листва дуба|Берёза|Листва берёзы|Печка|Алмазная руда|Железная руда|' +
    'Угольная руда|Булыжник|Доски|Песок|Деревян. блок|Верстак|Железн. блок|Вода|Сундук|Печка|' +
    'Гравий|Кирпичи|Глина|Алмазн. блок|Сухая пашня|Мокрая пашня|Песчаник|Гладк. песчаник|Бедрок|' +
    'Обсидиан|Незерак|Лава|Печка|Печка|Печка|Печка|Сундук|Сундук|Сундук|Пшеница (1)|Пшеница (2)|' +
    'Пшеница (3)|Пшеница|Огонь|Стекло|Трава|Факел|Кактус|Дверь|Лестница|Портал в Ад|Дверь|' +
    'Незер. кирпичи|Резн. незер. кирпичи|Потреск. незер. кирпичи|Незер. золот. руда|Блок рудн. золота|' +
    'Блок рудн. железа|Незер-кварц. руда|Кварцевый блок|Кварцевая колонна|Кварц. кирпичи|Эндерняк|' +
    'Спавнер мобов|Саженец дуба|Паутина|Рамка портала Энда|Рамка Энда (око)|Портал Энда',
  '|'
);

export const BLOCK_NAMES_EN: string[] = splitChar(
  '|Grass|Dirt|Stone|Oak Log|Oak Leaves|Birch Log|Birch Leaves|Furnace|Diamond Ore|Iron Ore|' +
    'Coal Ore|Cobblestone|Oak Planks|Sand|Birch Planks|Crafting Table|Iron Block|Water|Chest|Furnace|' +
    'Gravel|Bricks|Clay|Diamond Block|Dry Farmland|Wet Farmland|Sandstone|Smooth Sandstone|Bedrock|' +
    'Obsidian|Netherrack|Lava|Furnace|Furnace|Furnace|Furnace|Chest|Chest|Chest|Wheat (1)|Wheat (2)|' +
    'Wheat (3)|Wheat|Fire|Glass|Tall Grass|Torch|Cactus|Door|Ladder|Nether Portal|Door|' +
    'Nether Bricks|Chis. Nether Bricks|Cracked Nether Bricks|Nether Gold Ore|Raw Gold Block|' +
    'Raw Iron Block|Nether Quartz Ore|Quartz Block|Quartz Pillar|Quartz Bricks|End Stone|' +
    'Mob Spawner|Oak Sapling|Cobweb|End Portal Frame|End Frame (Eye)|End Portal',
  '|'
);

export const CREATIVE_BLOCKS: number[] = [
  1, 2, 3, 4, 5, 6, 7, 13, 12, 14, 21, 23, 27, 28,
  8, 16, 19, 17, 24, 22, 30, 31, 18, 32,
  45, 46, 47, 48, 49, 50, 64, 65, 66,
  53, 54, 55, 56, 57, 58, 59, 60, 61, 62, 63,
  67, 68, 69, 29,
];

export const ITEM_NAMES: string[] = splitChar(
  'Палка|Яйцо: Курица|Дер. топор|Дер. мотыга|Желез. топор|Ведро воды|Алмаз. поножи|Алмаз. нагрудник|' +
    'Перо|Яйцо: Свинья|Дер. кирка|Дер. лопата|Желез. мотыга|Пустое ведро|Алмаз. меч|Алмаз. ботинки|' +
    'Сырая свинина|Кам. лопата|Кам. топор|Дер. меч|Желез. кирка|Древ. уголь|Алмаз. кирка|Алмаз. лопата|' +
    'Жар. свинина|Кам. меч|Кам. кирка|Кам. мотыга|Желез. лопата|Алмаз|Алмаз. топор|Алмаз. мотыга|' +
    'Сырая курятина|Жар. курятина|Уголь|Желез. слиток|Желез. меч|Яблоко|Гнилая плоть|Комок глины|' +
    'Желез. самородок|Рудное железо|Желез. ботинки|Желез. поножи|Желез. нагрудник|Желез. шлем|Стрела|' +
    'Лук|Хлеб|Пшеница|Семена пшеницы|Огниво|Кремень|Кирпич|Кость|Алмаз. шлем||||Золотой нагрудник||' +
    'Нить|Незер-кварц|Ведро лавы|Золотое яблоко|Золотой шлем||||Золотые поножи|Яйцо: Зомби|' +
    'Яйцо: Скелет|Яйцо: Блейз|Огн. стержень|Огн. порошок|Жемчуг Края|Око Края|Сгусток магмы||' +
    'Золотые ботинки|Золотой меч|Золотая лопата|Золотая кирка|Золотая мотыга|Золотой топор|' +
    'Золотой самородок|Золотой слиток|Рудное золото||Яйцо: Магма-куб|Кристалл Края',
  '|'
);

export const ITEM_NAMES_EN: string[] = splitChar(
  'Stick|Egg: Chicken|Wood Axe|Wood Hoe|Iron Axe|Water Bucket|Diamond Legs|Diamond Chest|' +
    'Feather|Egg: Pig|Wood Pickaxe|Wood Shovel|Iron Hoe|Bucket|Diamond Sword|Diamond Boots|' +
    'Raw Porkchop|Stone Shovel|Stone Axe|Wood Sword|Iron Pickaxe|Charcoal|Diamond Pickaxe|Diamond Shovel|' +
    'Cooked Pork|Stone Sword|Stone Pickaxe|Stone Hoe|Iron Shovel|Diamond|Diamond Axe|Diamond Hoe|' +
    'Raw Chicken|Cooked Chicken|Coal|Iron Ingot|Iron Sword|Apple|Rotten Flesh|Clay Ball|' +
    'Iron Nugget|Raw Iron|Iron Boots|Iron Legs|Iron Chest|Iron Helmet|Arrow|' +
    'Bow|Bread|Wheat|Wheat Seeds|Flint & Steel|Flint|Brick|Bone|Diamond Helmet||||Gold Chest||' +
    'String|Nether Quartz|Lava Bucket|Golden Apple|Gold Helmet||||Gold Legs|Egg: Zombie|' +
    'Egg: Skeleton|Egg: Blaze|Blaze Rod|Blaze Powder|Ender Pearl|Eye of Ender|Magma Cream||' +
    'Gold Boots|Gold Sword|Gold Shovel|Gold Pickaxe|Gold Hoe|Gold Axe|' +
    'Gold Nugget|Gold Ingot|Raw Gold||Egg: Magma Cube|End Crystal',
  '|'
);

export const CREATIVE_ITEMS: number[] = ITEM_NAMES_EN.reduce<number[]>((acc, name, i) => {
  if (name.length > 0) acc.push(101 + i);
  return acc;
}, []);

export const ITEM_TABLE =
  'grass=1;dirt=2;stone=3;log=4;leaves=5;birch_log=6;birch_leaves=7;furnace=8;diamond_ore=9;iron_ore=10;' +
  'coal_ore=11;cobblestone=12;planks=13;sand=14;birch_planks=15;workbench=16;iron_block=17;water=18;chest=19;' +
  'gravel=21;bricks=22;clay=23;diamond_block=24;farmland=25;farmland_wet=26;sandstone=27;smooth_sandstone=28;' +
  'bedrock=29;obsidian=30;netherrack=31;lava=32;wheat_stage1=40;wheat_stage2=41;wheat_stage3=42;wheat_crop=43;' +
  'fire=44;glass=45;tall_grass=46;torch=47;cactus=48;door=49;ladder=50;portal=51;nether_bricks=53;' +
  'chiseled_nether_bricks=54;cracked_nether_bricks=55;nether_gold_ore=56;raw_gold_block=57;raw_iron_block=58;' +
  'nether_quartz_ore=59;quartz_block=60;quartz_pillar=61;quartz_bricks=62;end_stone=63;spawner=64;' +
  'oak_sapling=65;cobweb=66;end_portal_frame=67;end_portal_frame_eye=68;end_portal=69;stick=101;string=162;' +
  'feather=109;porkchop=117;cooked_porkchop=125;chicken=133;cooked_chicken=134;apple=138;golden_apple=165;' +
  'bread=149;wheat=150;seeds=151;rotten_flesh=139;bone=155;arrow=147;!bow=148;!flint_and_steel=152;flint=153;' +
  'clay_ball=140;brick=154;coal=135;charcoal=122;raw_iron=142;iron_nugget=141;iron_ingot=136;raw_gold=188;' +
  'gold_nugget=186;gold_ingot=187;diamond=130;nether_quartz=163;blaze_rod=174;blaze_powder=175;ender_pearl=176;' +
  'ender_eye=177;magma_cream=178;!bucket=114;!water_bucket=106;!lava_bucket=164;!wood_sword=120;' +
  '!wood_pickaxe=111;!wood_axe=103;!wood_shovel=112;!wood_hoe=104;!stone_sword=126;!stone_pickaxe=127;' +
  '!stone_axe=119;!stone_shovel=118;!stone_hoe=128;!iron_sword=137;!iron_pickaxe=121;!iron_axe=105;' +
  '!iron_shovel=129;!iron_hoe=113;!golden_sword=181;!golden_pickaxe=183;!golden_axe=185;!golden_shovel=182;' +
  '!golden_hoe=184;!diamond_sword=115;!diamond_pickaxe=123;!diamond_axe=131;!diamond_shovel=124;' +
  '!diamond_hoe=132;!iron_helmet=146;!iron_chestplate=145;!iron_leggings=144;!iron_boots=143;' +
  '!golden_helmet=166;!golden_chestplate=160;!golden_leggings=170;!golden_boots=180;!diamond_helmet=156;' +
  '!diamond_chestplate=108;!diamond_leggings=107;!diamond_boots=116;spawn_chicken=102;spawn_pig=110;' +
  'spawn_zombie=171;spawn_skeleton=172;spawn_blaze=173;spawn_magma=190;end_crystal=191;' +
  '*wood=4;*birch=6;*cobble=12;*crafting_table=16;*sapling=65;*web=66;*паутина=66;' +
  '*gold_chestplate=160;*gold_helmet=166;*gold_leggings=170;*gold_boots=180;*gold_sword=181;' +
  '*gold_shovel=182;*gold_pickaxe=183;*gold_hoe=184;*gold_axe=185;*crystal=191;*ender_crystal=191;*кристалл=191';

export function getItemIdByName(name: string): number {
  const len = ITEM_TABLE.length;
  let start = 0;
  while (start < len) {
    const eq = ITEM_TABLE.indexOf('=', start);
    if (eq === -1) break;
    let end = ITEM_TABLE.indexOf(';', eq + 1);
    if (end === -1) end = len;
    let ns = start;
    const first = ITEM_TABLE.charAt(ns);
    if (first === '!' || first === '*') ns++;
    if (end > eq + 1 && eq - ns === name.length && ITEM_TABLE.substring(ns, eq) === name) {
      return parseInt(ITEM_TABLE.substring(eq + 1, end), 10) || 0;
    }
    start = end + 1;
  }
  return 0;
}

export class SeededRandom {
  private seed: number;

  constructor(seed?: number) {
    this.seed = (seed !== undefined ? seed : Date.now() ^ Math.floor(Math.random() * 0x7fffffff)) | 0;
  }

  public nextFloat(): number {
    this.seed = (this.seed + 0x6d2b79f5) | 0;
    let t = Math.imul(this.seed ^ (this.seed >>> 15), 1 | this.seed);
    t = (t + Math.imul(t ^ (t >>> 7), 61 | t)) ^ t;
    return ((t ^ (t >>> 14)) >>> 0) / 4294967296;
  }

  public nextInt(bound: number): number {
    if (bound <= 0) return 0;
    return Math.floor(this.nextFloat() * bound);
  }
}
