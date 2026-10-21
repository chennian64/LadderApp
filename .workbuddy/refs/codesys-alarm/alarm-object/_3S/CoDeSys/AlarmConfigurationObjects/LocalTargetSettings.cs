using _3S.CoDeSys.Core.Components;
using _3S.CoDeSys.Core.TargetSettings;

namespace _3S.CoDeSys.AlarmConfigurationObjects;

[TypeGuid("{3BB1BC71-692D-4F11-BC41-4A9887D1419B}")]
internal class LocalTargetSettings : ITargetSettingsUser
{
	internal static IRegisteredTargetSetting Alarms => APEnvironment.TargetSettingsProvider.GetSetting("alarmmanager\\alarms");

	internal static IRegisteredTargetSetting Storage => APEnvironment.TargetSettingsProvider.GetSetting("alarmmanager\\storage");

	internal static IRegisteredTargetSetting Pagesize => APEnvironment.TargetSettingsProvider.GetSetting("alarmmanager\\pagesize");

	internal static IRegisteredTargetSetting RuntimeVersion => APEnvironment.TargetSettingsProvider.GetSetting("runtime_identification\\version");
}
