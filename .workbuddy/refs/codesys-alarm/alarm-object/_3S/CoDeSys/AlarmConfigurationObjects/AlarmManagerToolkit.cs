using System.Collections.Generic;
using _3S.CoDeSys.AlarmConfigurationObjects.CodeGeneration;
using _3S.CoDeSys.Core.Components;
using _3S.CoDeSys.Core.Objects;
using _3S.CoDeSys.ObjectManagerUtilities;

namespace _3S.CoDeSys.AlarmConfigurationObjects;

[TypeGuid("{D533FF5C-8CCA-4962-8368-B37DFDA6E111}")]
public class AlarmManagerToolkit : IAlarmManagerToolkit2, IAlarmManagerToolkit
{
	private const string ALL_VALUE = "__All";

	public string DetermineAlarmGroups(string stConfigurationValue, IMetaObjectStub mosAppl, out IAlarmGroupObject[] alarmGroups, out bool bAllSelected)
	{
		//IL_0166: Unknown result type (might be due to invalid IL or missing references)
		//IL_016c: Expected O, but got Unknown
		alarmGroups = null;
		bAllSelected = false;
		string result = null;
		if (string.IsNullOrEmpty(stConfigurationValue))
		{
			result = Strings.NoAlarmGroupsSelected_Error;
		}
		else
		{
			int num = 0;
			Dictionary<string, object> dictionary = new Dictionary<string, object>();
			if ("__All".Equals(stConfigurationValue))
			{
				bAllSelected = true;
			}
			else
			{
				string[] array = stConfigurationValue.Split(',');
				for (num = 0; num < array.Length; num++)
				{
					string key = array[num].Trim();
					if (!dictionary.ContainsKey(key))
					{
						dictionary.Add(key, null);
					}
				}
			}
			List<IObject> allObjects = ((IObjectManagerUtilities)APEnvironment.ObjectMgrUtilities).GetAllObjects(mosAppl.ProjectHandle, typeof(IAlarmGroupObject));
			List<IObject> list = new List<IObject>();
			foreach (IObject item in allObjects)
			{
				if (((IObjectManagerUtilities2)APEnvironment.ObjectMgrUtilities).HasParent(item.MetaObject, mosAppl))
				{
					list.Add(item);
				}
			}
			List<IObject> list2 = new List<IObject>();
			foreach (IObject item2 in list)
			{
				if (bAllSelected || dictionary.ContainsKey(item2.MetaObject.Name))
				{
					list2.Add(item2);
				}
			}
			alarmGroups = (IAlarmGroupObject[])(object)new IAlarmGroupObject[list2.Count];
			num = 0;
			foreach (IObject item3 in list2)
			{
				alarmGroups[num] = (IAlarmGroupObject)item3.MetaObject.Object;
				num++;
			}
		}
		return result;
	}

	public string DetermineAlarmClasses(string stConfigurationValue, IMetaObjectStub mosAppl, out IAlarmClassObject[] alarmClasses, out bool bAllSelected)
	{
		//IL_0166: Unknown result type (might be due to invalid IL or missing references)
		//IL_016c: Expected O, but got Unknown
		alarmClasses = null;
		bAllSelected = false;
		string result = null;
		if (string.IsNullOrEmpty(stConfigurationValue))
		{
			result = Strings.NoAlarmClassesSelected_Error;
		}
		else
		{
			int num = 0;
			Dictionary<string, object> dictionary = new Dictionary<string, object>();
			if ("__All".Equals(stConfigurationValue))
			{
				bAllSelected = true;
			}
			else
			{
				string[] array = stConfigurationValue.Split(',');
				for (num = 0; num < array.Length; num++)
				{
					string key = array[num].Trim();
					if (!dictionary.ContainsKey(key))
					{
						dictionary.Add(key, null);
					}
				}
			}
			List<IObject> allObjects = ((IObjectManagerUtilities)APEnvironment.ObjectMgrUtilities).GetAllObjects(mosAppl.ProjectHandle, typeof(IAlarmClassObject));
			List<IObject> list = new List<IObject>();
			foreach (IObject item in allObjects)
			{
				if (((IObjectManagerUtilities2)APEnvironment.ObjectMgrUtilities).HasParent(item.MetaObject, mosAppl))
				{
					list.Add(item);
				}
			}
			List<IObject> list2 = new List<IObject>();
			foreach (IObject item2 in list)
			{
				if (bAllSelected || dictionary.ContainsKey(item2.MetaObject.Name))
				{
					list2.Add(item2);
				}
			}
			alarmClasses = (IAlarmClassObject[])(object)new IAlarmClassObject[list2.Count];
			num = 0;
			foreach (IObject item3 in list2)
			{
				alarmClasses[num] = (IAlarmClassObject)item3.MetaObject.Object;
				num++;
			}
		}
		return result;
	}

	public string GetGeneratedArrayName(IAlarmGroupObject alarmGroup)
	{
		return GetGeneratedArrayName(alarmGroup, AlarmConfigurationSTCodeGenerator.AlarmConfigurationGvlName);
	}

	public string GetGeneratedArrayName(IAlarmGroupObject alarmGroup, string stGeneratedAlarmGVL)
	{
		return string.Format("{0}.{1}.{2}{3}", stGeneratedAlarmGVL, AlarmConfigurationSTCodeGenerator.AlarmConfigurationGlobalInstance, "gen_Arr", ((IObject)alarmGroup).MetaObject.Name);
	}

	public void GetGeneratedArraySubstrings(out string stArrayPrefix, out string stArraySuffixAlarms, out string stArraySuffixEvents)
	{
		stArrayPrefix = $"{AlarmConfigurationSTCodeGenerator.AlarmConfigurationGvlName}.{AlarmConfigurationSTCodeGenerator.AlarmConfigurationGlobalInstance}.gen_Inst_";
		stArraySuffixAlarms = "_AlarmGroup.gen_ArrAllAlarms";
		stArraySuffixEvents = "_AlarmGroup.gen_ArrAllEvents";
	}
}
