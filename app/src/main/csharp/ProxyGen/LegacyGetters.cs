using System;
using System.IO;
using System.Linq;
using Mono.Cecil;

namespace ProxyGen;

static class LegacyGetters
{
    public static int Add(string path)
    {
        using var module = ModuleDefinition.ReadModule(path, new ReaderParameters { InMemory = true });
        int changed = 0;
        foreach (var type in module.Types)
        {
            foreach (var property in type.Properties)
            {
                var getter = property.GetMethod;
                if (getter == null || !getter.IsPublic || getter.HasParameters) continue;
                var result = getter.ReturnType;
                while (result is RequiredModifierType modifier) result = modifier.ElementType;
                if (result is not ByReferenceType reference) continue;
                var value = type.Methods.FirstOrDefault(m => m.Name == "__" + getter.Name &&
                    m.IsStatic == getter.IsStatic && m.IsPrivate && !m.HasParameters && m.ReturnType.FullName == reference.ElementType.FullName);
                if (value == null || type.Methods.Any(m => m.Name == getter.Name && m.IsStatic == getter.IsStatic && !m.HasParameters &&
                    m.ReturnType.FullName == value.ReturnType.FullName)) continue;
                value.Name = getter.Name;
                value.IsPublic = true;
                value.IsSpecialName = true;
                changed++;
            }
        }
        if (changed > 0)
        {
            module.Write(path + ".new");
            File.Move(path + ".new", path, true);
        }
        Console.WriteLine($"ARM32: {changed} legacy value getters added");
        return 0;
    }
}
