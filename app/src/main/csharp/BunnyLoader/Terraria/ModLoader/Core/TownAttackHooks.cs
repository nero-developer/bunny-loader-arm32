using System;
using System.Runtime.InteropServices;
using BunnyLoader;
using Microsoft.Xna.Framework;
using Microsoft.Xna.Framework.Graphics;

namespace Terraria.ModLoader.Core;

internal static unsafe class TownAttackHooks
{
    struct AttackArgs
    {
        public int Damage;
        public float Knockback;
        public int Cooldown, Extra, Projectile, Delay;
        public float Speed, Gravity, Random, Aura;
        public int Width, Height, InBetween;
    }
    struct DrawArgs
    {
        public IntPtr Texture;
        public Rectangle Frame;
        public float Scale;
        public int Size;
        public Vector2 Offset;
    }

    internal static void Install(int type, NPCMethod flags, bool chat)
    {
        uint wanted = ((flags & NPCMethod.TownAttack) != 0 ? 1u : 0u) | ((flags & NPCMethod.TownAttackDraw) != 0 ? 2u : 0u) | (chat ? 4u : 0u);
        if (IntPtr.Size == 4 && (wanted & 1) != 0)
        {
            if (Host.Native()->InstallTownNPCHooks(type, 1, &Event) == 0) InstallProjectileAttack(type);
            wanted &= ~1u;
        }
        if (IntPtr.Size == 4 && (wanted & 2) != 0)
        {
            if (Host.Native()->InstallTownNPCHooks(type, 2, &Event) == 0) InstallDraw(type);
            wanted &= ~2u;
        }
        if (wanted != 0 && Host.Native()->InstallTownNPCHooks(type, wanted, &Event) == 0)
            throw new InvalidOperationException($"Town NPC hooks could not be installed for type {type}");
    }

    internal static void InstallAll()
    {
        if (IntPtr.Size == 4)
        {
            if (Host.Native()->InstallTownNPCHooks(-1, 1, &Event) == 0) InstallProjectileAttack(-1);
            return;
        }
        if (Host.Native()->InstallTownNPCHooks(-1, 1, &Event) == 0) throw new InvalidOperationException("Town NPC attack hooks could not be installed for every NPC");
    }

    static readonly System.Collections.Generic.HashSet<int> drawTypes = new();

    static int AttackType(NPC npc)
    {
        var types = Terraria.ID.NPCID.Sets.AttackType;
        int type = npc.type;
        return types.Pointer != IntPtr.Zero && (uint)type < (uint)types.Length ? types[type] : -1;
    }

    static void InstallDraw(int type)
    {
        drawTypes.Add(type);
        ItemHooks.Once("TownAttackDrawArm", () =>
        {
            ArmDrawHooks.Install();
            On_Main.DrawNPCExtras += (orig, self, npc, before, height, y, color, half, effects, screen) =>
            {
                var outer = ArmDrawHooks.Current;
                ArmDrawHooks.Current = default;
                try
                {
                    if (!npc.IsNull && (drawTypes.Contains(-1) || drawTypes.Contains(npc.type)))
                    {
                        int kind = AttackType(npc);
                        var ai = npc.ai;
                        if (ai.Pointer != IntPtr.Zero && ai.Length > 0 &&
                            ((kind == 1 && ai[0] == 12) || (kind == 3 && ai[0] == 15)))
                        {
                            ArmDrawHooks.Current.Npc = npc.Pointer;
                            ArmDrawHooks.Current.Attack = kind;
                        }
                    }
                    bool active = ArmDrawHooks.Current.Npc != IntPtr.Zero;
                    if (active) ArmDrawHooks.Enter();
                    try { orig(self, npc, before, height, y, color, half, effects, screen); }
                    finally { if (active) ArmDrawHooks.Leave(); }
                }
                finally { ArmDrawHooks.Current = outer; }
            };
        });
    }

    static readonly System.Collections.Generic.HashSet<int> projectileTypes = new();
    [ThreadStatic] static IntPtr attacker;

    static void InstallProjectileAttack(int type)
    {
        projectileTypes.Add(type);
        ItemHooks.Once("TownProjectileAttack", () =>
        {
            On_Projectile.NewProjectile_IEntitySource_float_float_float_float_int_int_float_int_float_float_float_NewProjectileModifier +=
                (orig, source, x, y, vx, vy, id, damage, knockback, owner, a, b, c, modifier) =>
                {
                    IntPtr current = attacker;
                    if (current == IntPtr.Zero)
                        return orig(source, x, y, vx, vy, id, damage, knockback, owner, a, b, c, modifier);
                    attacker = IntPtr.Zero;
                    try
                    {
                        NPC npc = new NPC(current);
                        float length = MathF.Sqrt(vx * vx + vy * vy);
                        float speed = length, gravity = 0, random = 0;
                        int delay = 0;
                        damage = (int)(damage * NPCExtraHooks.TownDamage(npc));
                        NPCLoader.TownNPCAttackStrength(npc, ref damage, ref knockback);
                        NPCLoader.TownNPCAttackProj(npc, ref id, ref delay);
                        NPCLoader.TownNPCAttackProjSpeed(npc, ref speed, ref gravity, ref random);
                        if (length > 0 && float.IsFinite(speed) && speed != length)
                        {
                            vx *= speed / length;
                            vy *= speed / length;
                        }
                        return orig(source, x, y, vx, vy, id, damage, knockback, owner, a, b, c, modifier);
                    }
                    finally { attacker = current; }
                };
            On_NPC.GetSwingStats += (orig, npc, max, tick, direction, width, height) =>
            {
                if (attacker != IntPtr.Zero && attacker == npc.Pointer && AttackType(npc) == 3)
                {
                    IntPtr previous = attacker;
                    attacker = IntPtr.Zero;
                    try { NPCLoader.TownNPCAttackSwing(npc, ref width, ref height); }
                    finally { attacker = previous; }
                }
                return orig(npc, max, tick, direction, width, height);
            };
            On_NPC.StrikeNPC += (orig, target, damage, knockback, direction, crit, network, owner) =>
            {
                IntPtr previous = attacker;
                if (network || previous == IntPtr.Zero || previous == target.Pointer)
                    return orig(target, damage, knockback, direction, crit, network, owner);
                attacker = IntPtr.Zero;
                try
                {
                    NPC npc = new(previous);
                    if (AttackType(npc) == 3 && npc.ai[0] == 15)
                    {
                        damage = (int)(damage * NPCExtraHooks.TownDamage(npc));
                        NPCLoader.TownNPCAttackStrength(npc, ref damage, ref knockback);
                    }
                    return orig(target, damage, knockback, direction, crit, network, owner);
                }
                finally { attacker = previous; }
            };
            int* lighting = NPCGates.Flag<On_Lighting.hook_AddLight_Vector2_float_float_float>();
            On_Lighting.AddLight_Vector2_float_float_float += (orig, position, r, g, b) =>
            {
                IntPtr previous = attacker;
                if (previous != IntPtr.Zero)
                {
                    NPC npc = new(previous);
                    if (AttackType(npc) == 2 && npc.ai[0] == 14)
                    {
                        float aura = 1;
                        attacker = IntPtr.Zero;
                        try { NPCLoader.TownNPCAttackMagic(npc, ref aura); }
                        finally { attacker = previous; }
                        if (float.IsFinite(aura))
                        {
                            r *= aura;
                            g *= aura;
                            b *= aura;
                        }
                    }
                }
                orig(position, r, g, b);
            };
            On_NPC.AI_007_TownEntities += (orig, npc) =>
            {
                IntPtr previous = attacker;
                attacker = projectileTypes.Contains(-1) || projectileTypes.Contains(npc.type) ? npc.Pointer : IntPtr.Zero;
                bool active = attacker != IntPtr.Zero && AttackType(npc) == 2;
                if (active) System.Threading.Interlocked.Increment(ref *lighting);
                try { orig(npc); }
                finally
                {
                    if (active) System.Threading.Interlocked.Decrement(ref *lighting);
                    attacker = previous;
                }
            };
        });
    }

    [UnmanagedCallersOnly]
    static void Event(int kind, IntPtr pointer, void* arguments)
    {
        NPC npc = new(pointer);
        try
        {
            if (kind == 6)
            {
                bool? value = NPCLoader.CanChat(npc);
                if (value.HasValue) *(int*)arguments = value.Value ? 1 : 0;
                return;
            }
            if (kind >= 4)
            {
                ref DrawArgs draw = ref *(DrawArgs*)arguments;
                Texture2D item = new(draw.Texture);
                if (kind == 4) NPCLoader.DrawTownAttackGun(npc, ref item, ref draw.Frame, ref draw.Scale, ref draw.Size);
                else NPCLoader.DrawTownAttackSwing(npc, ref item, ref draw.Frame, ref draw.Size, ref draw.Scale, ref draw.Offset);
                draw.Texture = item.Pointer;
                return;
            }
            ref AttackArgs args = ref *(AttackArgs*)arguments;
            args.Damage = (int)(args.Damage * NPCExtraHooks.TownDamage(npc));
            NPCLoader.TownNPCAttackStrength(npc, ref args.Damage, ref args.Knockback);
            NPCLoader.TownNPCAttackCooldown(npc, ref args.Cooldown, ref args.Extra);
            if (kind == 3) NPCLoader.TownNPCAttackSwing(npc, ref args.Width, ref args.Height);
            else
            {
                NPCLoader.TownNPCAttackProj(npc, ref args.Projectile, ref args.Delay);
                NPCLoader.TownNPCAttackProjSpeed(npc, ref args.Speed, ref args.Gravity, ref args.Random);
                if (kind == 1)
                {
                    bool inBetween = args.InBetween != 0;
                    NPCLoader.TownNPCAttackShoot(npc, ref inBetween);
                    args.InBetween = inBetween ? 1 : 0;
                }
                if (kind == 2) NPCLoader.TownNPCAttackMagic(npc, ref args.Aura);
            }
        }
        catch (Exception e) { ItemHooks.Report("Town NPC hooks", e); }
    }
}
