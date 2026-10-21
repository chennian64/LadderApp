using System;
using System.Drawing;
using _3S.CoDeSys.Core.Components;
using _3S.CoDeSys.Core.Objects;
using _3S.CoDeSys.ObjectManagerUtilities;

namespace _3S.CoDeSys.AlarmConfigurationObjects;

[TypeGuid("{788ACBC5-13A2-4365-90A8-B9757D27E5EE}")]
internal sealed class DatabaseFileAlarmStorageObjectFactory : AlarmConfigurationChildObjectFactory, IObjectFactory
{
	public Guid Namespace => Guids.ALARM_STORAGE_NAMESPACE;

	public string Name => Strings.DatabaseFileAlarmStorageObjectName;

	public string Description => Strings.DatabaseFileAlarmStorageObjectDescription;

	public override Icon SmallIcon => APEnvironment.Engine.ResourceManager.GetIcon(GetType(), "_3S.CoDeSys.AlarmConfigurationObjects.Resources.AlarmStorageFilesystemSmall.ico");

	public string ObjectBaseName => "AlarmStorage";

	public Type ObjectType => typeof(DatabaseFileAlarmStorageObject);

	public override IObject Create()
	{
		return (IObject)(object)new DatabaseFileAlarmStorageObject();
	}

	public override bool AcceptsParentObject(IObject parentObject)
	{
		bool flag = base.AcceptsParentObject(parentObject);
		if (flag)
		{
			int childObjectCount = ((IObjectManagerUtilities)APEnvironment.ObjectMgrUtilities).GetChildObjectCount(parentObject, typeof(IDatabaseFileAlarmStorageObject));
			flag = childObjectCount == 0;
		}
		if (flag)
		{
			flag = AlarmCommon.IsTargetSettingKeySet(parentObject, LocalTargetSettings.Storage);
		}
		return flag;
	}
}
