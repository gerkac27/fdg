using UnrealBuildTool;
using System.Collections.Generic;

// Цель сборки редактора (нужна, чтобы открыть проект в UE4 Editor / Mod Kit и играть через PIE).
public class HNMPProtoEditorTarget : TargetRules
{
	public HNMPProtoEditorTarget(TargetInfo Target) : base(Target)
	{
		Type = TargetType.Editor;
		ExtraModuleNames.Add("HNMPProto");
	}
}
