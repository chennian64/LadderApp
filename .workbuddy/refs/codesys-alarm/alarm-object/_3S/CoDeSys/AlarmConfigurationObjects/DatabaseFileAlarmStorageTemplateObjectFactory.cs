using System;
using System.Drawing;
using _3S.CoDeSys.Core.Components;
using _3S.CoDeSys.Core.Objects;

namespace _3S.CoDeSys.AlarmConfigurationObjects;

[TypeGuid("{CED79666-9336-424E-87AA-8CBA5B280036}")]
internal sealed class DatabaseFileAlarmStorageTemplateObjectFactory : AlarmConfigurationTemplateObjectFactory, IObjectFactory
{
	public Guid Namespace => Guids.ALARM_STORAGE_TEMPLATE_NAMESPACE;

	public string Name => Strings.DatabaseFileAlarmStorageTemplateObjectName;

	public string Description => Strings.DatabaseFileAlarmStorageTemplateObjectDescription;

	public override Icon SmallIcon => APEnvironment.Engine.ResourceManager.GetIcon(GetType(), "_3S.CoDeSys.AlarmConfigurationObjects.Resources.AlarmStorageTemplateSmall.ico");

	public string ObjectBaseName => "AlarmStorageTemplate";

	public Type ObjectType => typeof(DatabaseFileAlarmStorageTemplateObject);

	public override IObject Create()
	{
		return (IObject)(object)new DatabaseFileAlarmStorageTemplateObject();
	}

	public override bool AcceptsParentObject(IObject parentObject)
	{
		return parentObject == null;
	}
}
