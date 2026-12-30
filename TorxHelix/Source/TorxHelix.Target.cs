using UnrealBuildTool;

public class TorxHelixTarget : TargetRules
{
    public TorxHelixTarget(TargetInfo target) : base(target)
    {
        Type = TargetType.Game;
        DefaultBuildSettings = BuildSettingsVersion.V5;
        IncludeOrderVersion = EngineIncludeOrderVersion.Unreal5_6;
        ExtraModuleNames.Add("TorxHelix");
    }
}
