export enum GameState {
  MENU = 0,
  SETTINGS = 1,
  WORLDS = 2,
  CREATE = 3,
  GAME = 4,
  PAUSE = 5,
  INV = 6,
  DEL_WORLD = 7,
  CHEATS = 8,
  CHAT = 9,
  WORKBENCH = 10,
  FURNACE = 11,
  CHEST = 12,
  DEAD = 13,
  GAMERULES = 14,
}

export enum InputTarget {
  NONE = 0,
  RENDER = 1,
  WNAME = 2,
  PATTERN = 3,
  TIME = 4,
  CHAT = 5,
  LOD = 6,
  WSIZE = 7,
  ENTITYCOUNT = 8,
  HUD_SIZE = 9,
}

export enum MobType {
  CHICKEN = 0,
  PIG = 1,
  ZOMBIE = 2,
  SKELETON = 3,
  BLAZE = 4,
  MAGMA = 5,
  ENDERMAN = 6,
  SPIDER = 7,
  CRYSTAL = 8,
  DRAGON = 9,
}

export const DRAGON_MAX_HP = 100;

export class Arrow {
  public x: number;
  public y: number;
  public z: number;
  public vx: number;
  public vy: number;
  public vz: number;
  public ageTicks = 0;
  public fromPlayer: boolean;

  constructor(x: number, y: number, z: number, vx: number, vy: number, vz: number, fromPlayer: boolean) {
    this.x = x;
    this.y = y;
    this.z = z;
    this.vx = vx;
    this.vy = vy;
    this.vz = vz;
    this.fromPlayer = fromPlayer;
  }
}

export class DroppedItem {
  public itemId: number;
  public x: number;
  public y: number;
  public z: number;
  public vx: number;
  public vy: number;
  public vz: number;
  public ageTicks = 0;
  public isFlyingEye = false;
  public targetX = 0;
  public targetY = 0;
  public targetZ = 0;
  public count = 1;
  public isDeathDrop = false;

  constructor(id: number, x: number, y: number, z: number, vx: number, vy: number, vz: number) {
    this.itemId = id;
    this.x = x;
    this.y = y;
    this.z = z;
    this.vx = vx;
    this.vy = vy;
    this.vz = vz;
  }
}

export class Mob {
  public static readonly TYPE_CHICKEN = MobType.CHICKEN;
  public static readonly TYPE_PIG = MobType.PIG;
  public static readonly TYPE_ZOMBIE = MobType.ZOMBIE;
  public static readonly TYPE_SKELETON = MobType.SKELETON;
  public static readonly TYPE_BLAZE = MobType.BLAZE;
  public static readonly TYPE_MAGMA = MobType.MAGMA;
  public static readonly TYPE_ENDERMAN = MobType.ENDERMAN;
  public static readonly TYPE_SPIDER = MobType.SPIDER;
  public static readonly TYPE_CRYSTAL = MobType.CRYSTAL;
  public static readonly TYPE_DRAGON = MobType.DRAGON;
  public static readonly DRAGON_MAX_HP = DRAGON_MAX_HP;

  public type: number;
  public x: number;
  public y: number;
  public z: number;
  public vy = 0;
  public yaw = 0;
  public width: number;
  public height: number;
  public depth: number;
  public frontWidth: number;
  public hp: number;
  public hurtTicks = 0;
  public panicTicks = 0;
  public waitTicks = 0;
  public attackCooldown = 0;
  public jumpCooldown = 0;
  public flyTicks = 0;
  public webCooldown = 0;
  public dragonState = 0;
  public dragonTimer = 0;
  public dragonAngle = 0;
  public targetX: number;
  public targetZ: number;
  public onGround = false;
  public isFlying = false;

  constructor(type: number, x: number, y: number, z: number) {
    this.type = type;
    this.x = x;
    this.y = y;
    this.z = z;
    this.targetX = x;
    this.targetZ = z;
    if (type === MobType.CHICKEN) {
      this.width = 0.45; this.height = 0.55; this.depth = 0.45; this.hp = 4;
    } else if (type === MobType.PIG) {
      this.width = 0.65; this.height = 0.65; this.depth = 0.85; this.hp = 10;
    } else if (type === MobType.ZOMBIE) {
      this.width = 0.60; this.height = 1.65; this.depth = 0.45; this.hp = 20;
    } else if (type === MobType.SKELETON) {
      this.width = 0.45; this.height = 1.65; this.depth = 0.32; this.hp = 20;
    } else if (type === MobType.BLAZE) {
      this.width = 0.65; this.height = 1.65; this.depth = 0.65; this.hp = 20;
    } else if (type === MobType.MAGMA) {
      this.width = 0.70; this.height = 0.70; this.depth = 0.70; this.hp = 16;
    } else if (type === MobType.ENDERMAN) {
      this.width = 0.70; this.height = 2.40; this.depth = 0.70; this.hp = 40;
    } else if (type === MobType.SPIDER) {
      this.width = 2.00; this.height = 0.60; this.depth = 2.40; this.hp = 16;
      this.webCooldown = 160;
    } else if (type === MobType.CRYSTAL) {
      this.width = 1.00; this.height = 1.00; this.depth = 1.00; this.hp = 1;
    } else if (type === MobType.DRAGON) {
      this.frontWidth = 0.80;
      this.width = 2.40; this.height = 0.60; this.depth = 3.60; this.hp = DRAGON_MAX_HP;
      this.isFlying = true;
      this.dragonState = 0;
      this.dragonTimer = 260;
      return;
    } else {
      this.width = 0.70; this.height = 0.70; this.depth = 0.70; this.hp = 16;
    }
    this.frontWidth = this.width;
  }

  public isHostile(): boolean {
    return (
      this.type === MobType.ZOMBIE ||
      this.type === MobType.SKELETON ||
      this.type === MobType.BLAZE ||
      this.type === MobType.MAGMA ||
      this.type === MobType.SPIDER ||
      this.type === MobType.DRAGON
    );
  }

  public static getMobTypeByName(name: string | null): number {
    if (!name) return -1;
    if (name === 'chicken' || name === 'курица') return MobType.CHICKEN;
    if (name === 'pig' || name === 'свинья') return MobType.PIG;
    if (name === 'zombie' || name === 'зомби') return MobType.ZOMBIE;
    if (name === 'skeleton' || name === 'скелет') return MobType.SKELETON;
    if (name === 'blaze' || name === 'блейз' || name === 'ифрит') return MobType.BLAZE;
    if (name === 'magma' || name === 'magma_cube' || name === 'магма' || name === 'магмакуб') return MobType.MAGMA;
    if (name === 'enderman' || name === 'эндермен' || name === 'эндермэн') return MobType.ENDERMAN;
    if (name === 'spider' || name === 'паук') return MobType.SPIDER;
    if (name === 'crystal' || name === 'end_crystal' || name === 'ender_crystal' || name === 'кристалл') return MobType.CRYSTAL;
    if (name === 'dragon' || name === 'ender_dragon' || name === 'дракон') return MobType.DRAGON;
    return -1;
  }
}

export type SpawnerEntry = [number, number, number, number, number]; // [x, y, z, mobType, timer]
export type ChestData = [number[], number[]]; // [items[35], counts[35]]
