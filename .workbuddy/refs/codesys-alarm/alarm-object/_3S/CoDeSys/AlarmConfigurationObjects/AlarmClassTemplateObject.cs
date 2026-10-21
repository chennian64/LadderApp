using System;
using _3S.CoDeSys.Core;
using _3S.CoDeSys.Core.Components;
using _3S.CoDeSys.Core.Objects;

namespace _3S.CoDeSys.AlarmConfigurationObjects;

[TypeGuid("{85FA078B-3B6C-4016-982D-58D2D168FE81}")]
[StorageVersion("3.5.4.0")]
internal sealed class AlarmClassTemplateObject : AbstractAlarmClassObject, IAlarmClassTemplateObject, IAlarmClassObject, IObject, IGenericObject, IArchivable, ICloneable, IComparable
{
	public override Guid Namespace => Guids.ALARM_CLASS_TEMPLATE_NAMESPACE;

	public IAlarmClassObject CreateAlarmClass()
	{
		AlarmClassObject alarmClassObject = new AlarmClassObject();
		Copy(this, alarmClassObject);
		return (IAlarmClassObject)(object)alarmClassObject;
	}

	public override bool AcceptsParentObject(IObject parentObject)
	{
		return parentObject == null;
	}
}
