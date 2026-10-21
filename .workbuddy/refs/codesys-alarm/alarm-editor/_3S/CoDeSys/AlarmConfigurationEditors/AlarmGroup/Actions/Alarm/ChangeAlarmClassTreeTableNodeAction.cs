using _3S.CoDeSys.AlarmConfigurationEditors.AlarmGroup.TableModels;
using _3S.CoDeSys.AlarmConfigurationObjects;
using _3S.CoDeSys.Core.Objects;

namespace _3S.CoDeSys.AlarmConfigurationEditors.AlarmGroup.Actions.Alarm;

internal sealed class ChangeAlarmClassTreeTableNodeAction : AbstractAlarmTreeTableNodeAction, IUndoableAction
{
	private IAlarmClassObject _newAlarmClass;

	private IAlarmClassObject _oldAlarmClass;

	public string Description
	{
		get
		{
			string arg = "(none)";
			string arg2 = "(none)";
			if (_oldAlarmClass != null)
			{
				arg = ((IObject)_oldAlarmClass).MetaObject.Name;
			}
			if (_newAlarmClass != null)
			{
				arg2 = ((IObject)_newAlarmClass).MetaObject.Name;
			}
			return string.Format(Strings.ChangeAlarmClassTreeTableNodeAction_Description, arg, arg2);
		}
	}

	internal static IUndoableAction CreateAction(AlarmTreeTableNode node, int iCol, object value, IAlarmGroupObjectModel alarmGroupObjectModel, IAlarmGroupObjectEditorModelListener alarmGroupObjectEditorModelListener)
	{
		IUndoableAction result = null;
		IAlarmClassObject val = null;
		IAlarmClassObject val2 = (IAlarmClassObject)((value is IAlarmClassObject) ? value : null);
		if (val2 != null && alarmGroupObjectModel.AlarmGroupObjectToModify != null)
		{
			try
			{
				val = node.Alarm.GetAlarmClass(((IObject)alarmGroupObjectModel.AlarmGroupObjectToModify).MetaObject.ProjectHandle);
			}
			catch (AlarmClassNotFoundException)
			{
			}
			if ((val == null || (val != null && !((object)val2).Equals((object)val))) && alarmGroupObjectModel.AlarmGroupObjectToModify != null)
			{
				result = (IUndoableAction)(object)new ChangeAlarmClassTreeTableNodeAction(node, iCol, val, val2, alarmGroupObjectModel, alarmGroupObjectEditorModelListener);
			}
		}
		return result;
	}

	private ChangeAlarmClassTreeTableNodeAction(AlarmTreeTableNode node, int iCol, IAlarmClassObject oldAlarmClass, IAlarmClassObject newAlarmClass, IAlarmGroupObjectModel alarmGroupObjectModel, IAlarmGroupObjectEditorModelListener alarmGroupObjectEditorModelListener)
		: base(node, iCol, alarmGroupObjectModel, alarmGroupObjectEditorModelListener)
	{
		_newAlarmClass = newAlarmClass;
		_oldAlarmClass = oldAlarmClass;
	}

	public object Undo()
	{
		//IL_0007: Unknown result type (might be due to invalid IL or missing references)
		return SetAlarmClass(_oldAlarmClass);
	}

	public object Redo()
	{
		//IL_0007: Unknown result type (might be due to invalid IL or missing references)
		return SetAlarmClass(_newAlarmClass);
	}

	private EditorPosition SetAlarmClass(IAlarmClassObject alarmClass)
	{
		//IL_00a9: Unknown result type (might be due to invalid IL or missing references)
		_node.Alarm.SetAlarmClass(alarmClass);
		IAlarmGroupObject alarmGroupObjectToModify = _alarmGroupObjectModel.AlarmGroupObjectToModify;
		alarmGroupObjectToModify.GetAlarm(_node.Alarm.ID).SetAlarmClass(alarmClass);
		_alarmGroupObjectModel.AlarmTreeTableModel.RaiseChanged(_node);
		if (alarmClass != null && alarmClass.Archiving)
		{
			IAlarmStorageObject val = null;
			try
			{
				val = alarmGroupObjectToModify.GetAlarmStorage(((IObject)alarmGroupObjectToModify).MetaObject.ProjectHandle);
			}
			catch (AlarmStorageNotFoundException)
			{
			}
			if (val == null)
			{
				IAlarmStorageObject[] alarmStorageObjects = _alarmGroupObjectModel.AlarmStorageObjects;
				if (alarmStorageObjects != null)
				{
					for (int i = 0; i < alarmStorageObjects.Length; i++)
					{
						if (alarmStorageObjects[i] != null)
						{
							val = alarmStorageObjects[i];
						}
					}
				}
				_alarmGroupObjectEditorModelListener.StorageObjectChanged(val);
			}
		}
		return base.EditorPosition;
	}
}
