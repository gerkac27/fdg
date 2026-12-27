using UnrealBuildTool;
using System.Collections.Generic;

// Игровая цель сборки: используется и в редакторе Mod Kit (PIE с 2 игроками),
// и в запакованной сборке прототипа.
public class HNMPProtoTarget : TargetRules
{
	public HNMPProtoTarget(TargetInfo Target) : base(Target)
	{
		Type = TargetType.Game;
		ExtraModuleNames.Add("HNMPProto");
	}
}
