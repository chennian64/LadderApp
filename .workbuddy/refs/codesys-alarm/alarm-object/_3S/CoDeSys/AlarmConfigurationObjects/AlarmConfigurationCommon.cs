using _3S.CoDeSys.ApplicationObject;
using _3S.CoDeSys.Core.Objects;
using _3S.CoDeSys.ObjectManagerUtilities;

namespace _3S.CoDeSys.AlarmConfigurationObjects;

internal static class AlarmConfigurationCommon
{
	internal static bool AcceptsParentObject(IObject parentObject)
	{
		bool flag = false;
		if (parentObject is IApplicationObject)
		{
			int childObjectCount = ((IObjectManagerUtilities)APEnvironment.ObjectMgrUtilities).GetChildObjectCount(parentObject, typeof(IAlarmConfigurationObject));
			flag = childObjectCount == 0;
			if (flag)
			{
				IMetaObjectStub val = ((IObjectManagerUtilities)APEnvironment.ObjectMgrUtilities).FindOwningObject(parentObject.MetaObject.ProjectHandle, parentObject.MetaObject.ObjectGuid, typeof(IApplicationObject));
				flag = val == null;
			}
		}
		if (flag)
		{
			flag = AlarmCommon.IsTargetSettingKeySet(parentObject, LocalTargetSettings.Alarms);
		}
		return flag;
	}
}
