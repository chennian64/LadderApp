using System;
using _3S.CoDeSys.Core;
using _3S.CoDeSys.Core.Components;
using _3S.CoDeSys.Core.Objects;
using _3S.CoDeSys.RuntimeStorage;

namespace _3S.CoDeSys.AlarmConfigurationObjects;

[TypeGuid("{5E465C76-4920-42CC-8A86-697EF82A0F6D}")]
[StorageVersion("3.5.4.0")]
internal sealed class DatabaseFileAlarmStorageTemplateObject : AbstractAlarmStorageObject, IDatabaseFileAlarmStorageTemplateObject, IDatabaseFileAlarmStorageObject, IAlarmStorageObject, IObject, IGenericObject, IArchivable, ICloneable, IComparable, IDatabaseFileRuntimeStorage, IRuntimeStorage
{
	public override Guid Namespace => Guids.ALARM_STORAGE_TEMPLATE_NAMESPACE;

	public IDatabaseFileAlarmStorageObject CreateAlarmStorage()
	{
		DatabaseFileAlarmStorageObject databaseFileAlarmStorageObject = new DatabaseFileAlarmStorageObject();
		Copy(this, databaseFileAlarmStorageObject);
		return (IDatabaseFileAlarmStorageObject)(object)databaseFileAlarmStorageObject;
	}

	public override bool AcceptsParentObject(IObject parentObject)
	{
		return parentObject == null;
	}
}
