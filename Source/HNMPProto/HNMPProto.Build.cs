using UnrealBuildTool;

// Модуль прототипа. Никаких внешних плагинов и чужих библиотек:
// только штатные модули UE4, необходимые для репликации и UI-заглушки.
public class HNMPProto : ModuleRules
{
	public HNMPProto(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		PublicDependencyModuleNames.AddRange(new string[]
		{
			"Core",
			"CoreUObject",
			"Engine",
			"InputCore",
			"OnlineSubsystem",      // создание/поиск LAN-сессии (хост виден в списке)
			"OnlineSubsystemUtils"  // стандартный IpNetDriver и хелперы
		});
	}
}
