// Copyright (c) Xidian Campus AirSim project.

using UnrealBuildTool;
using System.Collections.Generic;

public class XidianCampusAirSimTarget : TargetRules
{
	public XidianCampusAirSimTarget(TargetInfo Target) : base(Target)
	{
		Type = TargetType.Game;
		DefaultBuildSettings = BuildSettingsVersion.V2;
		ExtraModuleNames.AddRange(new string[] { "XidianCampusAirSim" });
	}
}
