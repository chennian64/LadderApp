using System;
using System.Drawing;
using _3S.CoDeSys.Core.Components;
using _3S.CoDeSys.Core.Objects;

namespace _3S.CoDeSys.AlarmConfigurationObjects;

[TypeGuid("{060F8799-F661-4043-8D59-FE05CD42AB6A}")]
internal sealed class AlarmGroupObjectFactory : AlarmConfigurationChildObjectFactory, IObjectFactory
{
	public Guid Namespace => Guids.ALARM_GROUP_NAMESPACE;

	public string Name => Strings.AlarmGroupObjectName;

	public string Description => Strings.AlarmGroupObjectDescription;

	public override Icon SmallIcon => APEnvironment.Engine.ResourceManager.GetIcon(GetType(), "_3S.CoDeSys.AlarmConfigurationObjects.Resources.AlarmGroupSmall.ico");

	public string ObjectBaseName => "AlarmGroup";

	public Type ObjectType => typeof(AlarmGroupObject);

	public override IObject Create()
	{
		return (IObject)(object)new AlarmGroupObject();
	}
}
