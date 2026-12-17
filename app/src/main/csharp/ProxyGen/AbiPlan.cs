using System.Collections.Generic;

namespace ProxyGen;

enum ArgMode { Value, Ref, Out, In, This, ThisRef, MethodInfo }

enum Placement { X, D, HfaD, CompositeX, ByRefCopy, Pointer, ArmStruct }

sealed class ArgPlan
{
    public string Name = "";
    public TypeUse Use = null!;
    public ArgMode Mode;
    public Placement Place;
    public int X = -1, XCount;
    public int D = -1, DCount;
    public List<(string Type, string Name)> Raw = new();
}

sealed class RetPlan
{
    public TypeUse Use = null!;
    public string Kind = "Int";
    public string RawType = "void";
    public bool Indirect;
    public bool ByRef;
}

sealed class MethodPlan
{
    public List<ArgPlan> Args = new();
    public RetPlan Ret = null!;
    public List<(string Type, string Name)> Raw = new();
    public string? Error;
}

static class Aapcs
{
    static MethodPlan PlanArm32(List<ArgPlan> args, RetPlan ret)
    {
        var plan = new MethodPlan { Args = args, Ret = ret };
        var result = ret.Use;
        ret.Indirect = !ret.ByRef && result.Abi == AbiClass.Composite && result.Size > 4;
        (ret.Kind, ret.RawType) = ret.ByRef ? ("ArmWord", "nint") : result.Abi switch
        {
            AbiClass.Void => ("ArmVoid", "void"),
            AbiClass.Int when result.Size > 4 => ("ArmLong", "long"),
            AbiClass.Int => ("ArmWord", "nint"),
            AbiClass.F32 => ("ArmFloat", "float"),
            AbiClass.F64 => ("ArmDouble", "double"),
            _ when ret.Indirect => ("ArmIndirect", ArmStruct(result)),
            _ => ("ArmWord", "uint"),
        };
        int word = ret.Indirect ? 1 : 0;
        foreach (var arg in args)
        {
            var use = arg.Use;
            bool address = arg.Mode != ArgMode.Value;
            int size = address ? 4 : use.Size;
            if (!address && use.Align == 8) word = (word + 1) & ~1;
            arg.X = word;
            arg.XCount = (size + 3) / 4;
            word += arg.XCount;
            if (size <= 0 || word > 32 || (!address && use.Align > 8))
            {
                plan.Error = $"argument '{arg.Name}' does not fit the ARM32 call frame";
                return plan;
            }
            arg.Place = address ? Placement.Pointer : use.Abi switch
            {
                AbiClass.Int => Placement.X,
                AbiClass.F32 or AbiClass.F64 => Placement.D,
                _ => Placement.ArmStruct,
            };
            string type = address ? "nint" : use.Abi switch
            {
                AbiClass.Int => size > 4 ? "long" : "nint",
                AbiClass.F32 => "float",
                AbiClass.F64 => "double",
                _ => ArmStruct(use),
            };
            arg.Raw.Add((type, $"r{plan.Raw.Count}"));
            plan.Raw.AddRange(arg.Raw);
        }
        return plan;
    }

    static string ArmStruct(TypeUse use) =>
        $"global::BunnyLoader.Generated.ArmValue{use.Size}_{use.Align}";

    public static MethodPlan Plan(List<ArgPlan> args, RetPlan ret, int pointerSize)
    {
        if (pointerSize == 4) return PlanArm32(args, ret);
        var plan = new MethodPlan { Args = args, Ret = ret };
        int ngrn = 0, nsrn = 0, nsaa = 0, pad = 0, raw = 0;

        bool TakeInt(ArgPlan a, int count)
        {
            if (ngrn + count <= 8)
            {
                a.X = ngrn;
                a.XCount = count;
                ngrn += count;
                for (int i = 0; i < count; i++) a.Raw.Add(("long", $"r{raw++}"));
                return true;
            }
            while (ngrn < 8)
            {
                plan.Raw.Add(("long", $"pad{pad++}"));
                ngrn++;
            }
            if (nsaa + count > 8) return false;
            a.X = 8 + nsaa;
            a.XCount = count;
            nsaa += count;
            for (int i = 0; i < count; i++) a.Raw.Add(("long", $"r{raw++}"));
            return true;
        }

        foreach (ArgPlan a in args)
        {
            bool ok;
            TypeUse u = a.Use;
            if (a.Mode is ArgMode.Ref or ArgMode.Out or ArgMode.In or ArgMode.ThisRef)
            {
                a.Place = Placement.Pointer;
                ok = TakeInt(a, 1);
            }
            else if (u.Abi == AbiClass.Int)
            {
                a.Place = Placement.X;
                ok = TakeInt(a, 1);
            }
            else if (u.Abi is AbiClass.F32 or AbiClass.F64)
            {
                a.Place = Placement.D;
                ok = nsrn < 8;
                if (ok)
                {
                    a.D = nsrn++;
                    a.DCount = 1;
                    a.Raw.Add((u.Abi == AbiClass.F32 ? "float" : "double", $"r{raw++}"));
                }
            }
            else if (u.Abi == AbiClass.Composite)
            {
                if (u.Size > 16)
                {
                    a.Place = Placement.ByRefCopy;
                    ok = TakeInt(a, 1);
                }
                else if (u.Hfa != HfaKind.None)
                {
                    a.Place = Placement.HfaD;
                    ok = nsrn + u.HfaCount <= 8;
                    if (ok)
                    {
                        a.D = nsrn;
                        a.DCount = u.HfaCount;
                        nsrn += u.HfaCount;
                        for (int i = 0; i < u.HfaCount; i++) a.Raw.Add((u.Hfa == HfaKind.F32 ? "float" : "double", $"r{raw++}"));
                    }
                }
                else
                {
                    a.Place = Placement.CompositeX;
                    ok = u.Align <= 8 && TakeInt(a, (u.Size + 7) / 8);
                }
            }
            else
            {
                ok = false;
            }
            if (!ok)
            {
                plan.Error = $"argument '{a.Name}' does not fit the supported registers";
                return plan;
            }
            plan.Raw.AddRange(a.Raw);
        }

        TypeUse r = ret.Use;
        if (ret.ByRef)
        {
            ret.Kind = "Int";
            ret.RawType = "long";
        }
        else switch (r.Abi)
        {
            case AbiClass.Void: ret.Kind = "Int"; ret.RawType = "void"; break;
            case AbiClass.Int: ret.Kind = "Int"; ret.RawType = "long"; break;
            case AbiClass.F32: ret.Kind = "F32"; ret.RawType = "float"; break;
            case AbiClass.F64: ret.Kind = "F64"; ret.RawType = "double"; break;
            case AbiClass.Composite:
                if (r.Size > 16)
                {
                    ret.Kind = "Indirect";
                    ret.Indirect = true;
                    ret.RawType = $"global::BunnyLoader.Generated.RetBuf{r.Size}";
                }
                else if (r.Hfa == HfaKind.F32)
                {
                    ret.Kind = $"H{r.HfaCount}F";
                    ret.RawType = $"{TypeMap.RT}.RetH{r.HfaCount}F";
                }
                else if (r.Hfa == HfaKind.F64)
                {
                    ret.Kind = $"H{r.HfaCount}D";
                    ret.RawType = $"{TypeMap.RT}.RetH{r.HfaCount}D";
                }
                else
                {
                    ret.Kind = "S16";
                    ret.RawType = $"{TypeMap.RT}.RetS16";
                }
                break;
        }
        return plan;
    }
}
