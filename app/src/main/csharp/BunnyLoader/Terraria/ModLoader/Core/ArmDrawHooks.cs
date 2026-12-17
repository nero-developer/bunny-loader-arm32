using System;
using BunnyLoader.Interop;
using Microsoft.Xna.Framework;
using Microsoft.Xna.Framework.Graphics;

namespace Terraria.ModLoader.Core;

internal static unsafe class ArmDrawHooks
{
    internal struct Scope
    {
        internal IntPtr Npc, Texture;
        internal int Attack;
        internal float Rotation, Scale;
        internal bool Applied;
    }

    [ThreadStatic] internal static Scope Current;

    static int* active;

    internal static void Enter() => System.Threading.Interlocked.Increment(ref *active);
    internal static void Leave() => System.Threading.Interlocked.Decrement(ref *active);

    internal static void Install()
    {
        ItemHooks.Once("ArmSpriteDraw", () =>
        {
            active = NPCGates.Flag<On_SpriteBatch.hook_Draw_Texture2D_Vector2_Nullable_Color_float_Vector2_float_SpriteEffects_float>();
            NPCGates.Flag<On_SpriteBatch.hook_Draw_Texture2D_Vector2_refRectangle_Color_float_Vector2_float_SpriteEffects_float>(active);
            NPCGates.Flag<On_SpriteBatch.hook_Draw_Texture2D_refVector2_refRectangle_refColor_float_Vector2_float_SpriteEffects>(active);
            On_SpriteBatch.Draw_Texture2D_Vector2_Nullable_Color_float_Vector2_float_SpriteEffects_float +=
                (orig, batch, texture, position, source, color, rotation, origin, scale, effects, depth) =>
                {
                    if (source.HasValue && !Current.Applied && (Current.Texture != IntPtr.Zero || Current.Npc != IntPtr.Zero))
                    {
                        Rectangle frame = source.Value;
                        if (Adjust(ref texture, ref position, ref frame, ref rotation, ref scale))
                            source = new GameNullable<Rectangle>(frame);
                    }
                    orig(batch, texture, position, source, color, rotation, origin, scale, effects, depth);
                };
            On_SpriteBatch.Draw_Texture2D_Vector2_refRectangle_Color_float_Vector2_float_SpriteEffects_float += Draw;
            On_SpriteBatch.Draw_Texture2D_refVector2_refRectangle_refColor_float_Vector2_float_SpriteEffects += DrawRef;
        });
    }

    static void Draw(On_SpriteBatch.orig_Draw_Texture2D_Vector2_refRectangle_Color_float_Vector2_float_SpriteEffects_float orig,
        SpriteBatch batch, Texture2D texture, Vector2 position, ref Rectangle frame, Color color, float rotation,
        Vector2 origin, float scale, SpriteEffects effects, float depth)
    {
        Rectangle local = frame;
        if (Adjust(ref texture, ref position, ref local, ref rotation, ref scale))
            orig(batch, texture, position, ref local, color, rotation, origin, scale, effects, depth);
        else
            orig(batch, texture, position, ref frame, color, rotation, origin, scale, effects, depth);
    }

    static void DrawRef(On_SpriteBatch.orig_Draw_Texture2D_refVector2_refRectangle_refColor_float_Vector2_float_SpriteEffects orig,
        SpriteBatch batch, Texture2D texture, ref Vector2 position, ref Rectangle frame, ref Color color, float rotation,
        Vector2 origin, float scale, SpriteEffects effects)
    {
        Vector2 pos = position;
        Rectangle local = frame;
        if (Adjust(ref texture, ref pos, ref local, ref rotation, ref scale))
            orig(batch, texture, ref pos, ref local, ref color, rotation, origin, scale, effects);
        else
            orig(batch, texture, ref position, ref frame, ref color, rotation, origin, scale, effects);
    }

    static bool Adjust(ref Texture2D texture, ref Vector2 position, ref Rectangle frame, ref float rotation, ref float scale)
    {
        if (Current.Applied) return false;
        if (Current.Texture != IntPtr.Zero)
        {
            if (texture.Pointer != Current.Texture) return false;
            Current.Applied = true;
            if (float.IsFinite(Current.Rotation)) rotation += Current.Rotation;
            if (float.IsFinite(Current.Scale)) scale *= Current.Scale;
            return true;
        }
        if (Current.Npc == IntPtr.Zero) return false;
        Current.Applied = true;
        NPC npc = new(Current.Npc);
        Texture2D item = texture;
        Rectangle rect = frame;
        float factor = scale;
        Vector2 offset = default;
        if (Current.Attack == 1)
        {
            int holdout = 0;
            NPCLoader.DrawTownAttackGun(npc, ref item, ref rect, ref factor, ref holdout);
            offset.X = holdout * npc.direction;
        }
        else
        {
            int size = frame.Width;
            NPCLoader.DrawTownAttackSwing(npc, ref item, ref rect, ref size, ref factor, ref offset);
            if (size > 0 && frame.Width > 0) factor *= (float)size / frame.Width;
        }
        if (item.Pointer == IntPtr.Zero || rect.Width <= 0 || rect.Height <= 0 || !float.IsFinite(factor)) return false;
        texture = item;
        frame = rect;
        scale = factor;
        if (float.IsFinite(offset.X) && float.IsFinite(offset.Y)) position += offset;
        return true;
    }
}
