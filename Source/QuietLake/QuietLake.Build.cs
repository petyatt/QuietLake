using UnrealBuildTool;
public class QuietLake : ModuleRules
{
    public QuietLake(ReadOnlyTargetRules Target) : base(Target)
    {
        PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
        RuntimeDependencies.Add("$(ProjectDir)/Content/Maps/LakeGround.bin", StagedFileType.UFS);
        bUseUnity = false; // Keep file-local helpers isolated in clean and adaptive builds.
        PublicDependencyModuleNames.AddRange(new string[] { "Core", "CoreUObject", "Engine", "InputCore", "ProceduralMeshComponent", "DynamicWind", "AnimationCore", "CableComponent", "UMG", "Slate", "SlateCore", "Json", "JsonUtilities", "PCG", "Landscape", "Water" });
        PrivateDependencyModuleNames.AddRange(new string[] { "RenderCore", "RHI" });
        // The level builder (LakeLevel.cpp) spawns actors through the editor's factories.
        if (Target.bBuildEditor) PrivateDependencyModuleNames.AddRange(new string[] { "UnrealEd", "AssetRegistry", "MeshDescription", "StaticMeshDescription" });
    }
}
