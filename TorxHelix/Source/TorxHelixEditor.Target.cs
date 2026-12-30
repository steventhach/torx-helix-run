using UnrealBuildTool;

public class TorxHelixEditorTarget : TargetRules
{
    public TorxHelixEditorTarget(TargetInfo target) : base(target)
    {
        Type = TargetType.Editor;
        DefaultBuildSettings = BuildSettingsVersion.V5;
        IncludeOrderVersion = EngineIncludeOrderVersion.Unreal5_6;
        ExtraModuleNames.Add("TorxHelix");
    }
}
