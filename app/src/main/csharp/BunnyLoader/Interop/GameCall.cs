using System;

namespace BunnyLoader.Interop;

internal unsafe ref struct GameCall
{
    CallFrame frame;
    int x, d;

    public static GameCall Returning(RetKind kind)
    {
        var call = new GameCall();
        call.frame.Ret = IntPtr.Size == 8 ? kind : kind switch
        {
            RetKind.Int => RetKind.ArmWord,
            RetKind.F32 => RetKind.ArmFloat,
            RetKind.F64 => RetKind.ArmDouble,
            RetKind.H2F => RetKind.ArmIndirect,
            _ => throw new NotSupportedException($"Unsupported ARM32 return kind: {kind}"),
        };
        if (call.frame.Ret == RetKind.ArmIndirect)
        {
            call.x = 1;
            call.frame.RetSize = 8;
        }
        return call;
    }

    public void Arg(IntPtr value)
    {
        if (IntPtr.Size == 4) ArmArg(value);
        else Arg((long)value);
    }

    public void Arg(long value)
    {
        if (IntPtr.Size == 4)
        {
            ArmArg(value);
            return;
        }
        if (x >= 16) throw new InvalidOperationException("GameCall: integer register overflow");
        fixed (long* registers = frame.X) registers[x++] = value;
    }

    public void Arg(float value)
    {
        if (IntPtr.Size == 4)
        {
            ArmArg(value);
            return;
        }
        if (d >= 8) throw new InvalidOperationException("GameCall: floating-point register overflow");
        fixed (ulong* registers = frame.D) registers[d++] = Abi.F32(value);
    }

    void ArmArg<T>(T value) where T : unmanaged
    {
        if (typeof(T) == typeof(double) || typeof(T) == typeof(long) || typeof(T) == typeof(ulong))
            x = (x + 1) & ~1;
        int words = (sizeof(T) + 3) / 4;
        if (words > 32 - x) throw new InvalidOperationException("GameCall: ARM32 argument overflow");
        fixed (long* registers = frame.X) *(T*)((uint*)registers + x) = value;
        x += words;
    }

    public void Arg<T>(T value) where T : unmanaged
    {
        if (IntPtr.Size == 4)
        {
            ArmArg(value);
            return;
        }
        if (x + (sizeof(T) + 7) / 8 > 16) throw new InvalidOperationException("GameCall: argument overflow");
        if (sizeof(T) > 16) throw new NotSupportedException("GameCall: structs over 16 bytes go by reference");
        fixed (long* registers = frame.X) *(T*)(registers + x) = value;
        x += (sizeof(T) + 7) / 8;
    }

    public long Invoke(IntPtr fn)
    {
        fixed (CallFrame* f = &frame)
        {
            if (f->Ret == RetKind.ArmIndirect)
            {
                f->Indirect = (IntPtr)f->Out;
                *(uint*)f->X = (uint)f->Out;
            }
            GameInterop.Call(fn, f);
            return (long)f->Out[0];
        }
    }
}
