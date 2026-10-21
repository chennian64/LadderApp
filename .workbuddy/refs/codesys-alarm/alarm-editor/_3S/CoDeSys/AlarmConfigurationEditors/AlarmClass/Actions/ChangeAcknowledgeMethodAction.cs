using System.Collections.Generic;
using _3S.CoDeSys.AlarmConfigurationEditors.AlarmClass.TableModels;
using _3S.CoDeSys.AlarmConfigurationObjects;
using _3S.CoDeSys.Core.Objects;

namespace _3S.CoDeSys.AlarmConfigurationEditors.AlarmClass.Actions;

internal sealed class ChangeAcknowledgeMethodAction : AbstractAction, IUndoableAction
{
	private AcknowledgeMethod _oldAcknowledgeMethod;

	private AcknowledgeMethod _newAcknowledgeMethod;

	private AlarmNotificationTreeTableModel _oldAlarmNotificationTableModel;

	private AlarmNotificationTreeTableModel _newAlarmNotificationTableModel;

	private IAlarmNotificationAction[] _oldAlarmNotificationActions;

	private IAlarmNotificationAction[] _newAlarmNotificationActions;

	private DisplayOptionsTreeTableModel _oldDisplayOptionsTableModel;

	private DisplayOptionsTreeTableModel _newDisplayOptionsTableModel;

	private Dictionary<AlarmState, IDisplayOptions> _oldDisplayOptions = new Dictionary<AlarmState, IDisplayOptions>();

	private Dictionary<AlarmState, IDisplayOptions> _newDisplayOptions = new Dictionary<AlarmState, IDisplayOptions>();

	public string Description => string.Format(Strings.ChangeAcknowledgeMethodAction_Description, _oldAcknowledgeMethod, _newAcknowledgeMethod);

	internal ChangeAcknowledgeMethodAction(AcknowledgeMethod oldAcknowledgeMethod, AcknowledgeMethod newAcknowledgeMethod, AlarmNotificationTreeTableModel oldAlarmNotificationTableModel, AlarmNotificationTreeTableModel newAlarmNotificationTableModel, DisplayOptionsTreeTableModel oldDisplayOptionsTableModel, DisplayOptionsTreeTableModel newDisplayOptionsTableModel, IAlarmClassObjectModel alarmClassObjectModel, IAlarmClassObjectEditorModelListener alarmClassObjectEditorModelListener)
		: base(alarmClassObjectModel, alarmClassObjectEditorModelListener)
	{
		//IL_0021: Unknown result type (might be due to invalid IL or missing references)
		//IL_0022: Unknown result type (might be due to invalid IL or missing references)
		//IL_0028: Unknown result type (might be due to invalid IL or missing references)
		//IL_0029: Unknown result type (might be due to invalid IL or missing references)
		//IL_0074: Unknown result type (might be due to invalid IL or missing references)
		//IL_00b0: Unknown result type (might be due to invalid IL or missing references)
		_oldAcknowledgeMethod = oldAcknowledgeMethod;
		_newAcknowledgeMethod = newAcknowledgeMethod;
		_oldAlarmNotificationTableModel = oldAlarmNotificationTableModel;
		_newAlarmNotificationTableModel = newAlarmNotificationTableModel;
		_oldDisplayOptionsTableModel = oldDisplayOptionsTableModel;
		_newDisplayOptionsTableModel = newDisplayOptionsTableModel;
		_newDisplayOptionsTableModel.Merge(_oldDisplayOptionsTableModel);
		_newAlarmNotificationTableModel.Merge(_oldAlarmNotificationTableModel);
		AlarmState[] states = APEnvironment.AlarmStateGraphFactory.CreateInstance(oldAcknowledgeMethod).States;
		for (int i = 0; i < states.Length; i++)
		{
			_oldDisplayOptions.Add(states[i], alarmClassObjectModel.AlarmClassObjectToModify.GetDisplayOptions(states[i]));
		}
		states = APEnvironment.AlarmStateGraphFactory.CreateInstance(newAcknowledgeMethod).States;
		for (int j = 0; j < states.Length; j++)
		{
			IDisplayOptions value = null;
			if (_oldDisplayOptions.TryGetValue(states[j], out value))
			{
				_newDisplayOptions.Add(states[j], value);
			}
		}
		_oldAlarmNotificationActions = alarmClassObjectModel.AlarmClassObjectToModify.NotificationActions;
		AlarmNotificationTreeTableNode[] nodes = _newAlarmNotificationTableModel.Nodes;
		List<IAlarmNotificationAction> list = new List<IAlarmNotificationAction>();
		if (nodes != null)
		{
			for (int k = 0; k < nodes.Length; k++)
			{
				if (nodes[k].AlarmNotificationAction != null)
				{
					list.Add(nodes[k].AlarmNotificationAction);
				}
			}
		}
		_newAlarmNotificationActions = list.ToArray();
	}

	public object Undo()
	{
		//IL_000c: Unknown result type (might be due to invalid IL or missing references)
		//IL_001d: Unknown result type (might be due to invalid IL or missing references)
		//IL_0075: Unknown result type (might be due to invalid IL or missing references)
		//IL_007a: Unknown result type (might be due to invalid IL or missing references)
		//IL_0086: Unknown result type (might be due to invalid IL or missing references)
		//IL_00c8: Unknown result type (might be due to invalid IL or missing references)
		_alarmClassObjectModel.AlarmClassObjectToModify.AcknowledgeMethod = _oldAcknowledgeMethod;
		_alarmClassObjectEditorModelListener.AcknowledgeMethodChanged(_oldAcknowledgeMethod);
		_alarmClassObjectEditorModelListener.SetTableModel(_oldAlarmNotificationTableModel);
		_alarmClassObjectEditorModelListener.SetTableModel(_oldDisplayOptionsTableModel);
		_alarmClassObjectModel.SetTableModels(_oldAlarmNotificationTableModel, _oldDisplayOptionsTableModel);
		foreach (AlarmState key in _newDisplayOptions.Keys)
		{
			_alarmClassObjectModel.AlarmClassObjectToModify.RemoveDisplayOptions(key);
		}
		foreach (KeyValuePair<AlarmState, IDisplayOptions> oldDisplayOption in _oldDisplayOptions)
		{
			_alarmClassObjectModel.AlarmClassObjectToModify.SetDisplayOptions(oldDisplayOption.Key, oldDisplayOption.Value);
		}
		if (_newAlarmNotificationActions != null)
		{
			int num = _newAlarmNotificationActions.Length;
			if (0 < num)
			{
				for (int num2 = num - 1; num2 >= 0; num2--)
				{
					_alarmClassObjectModel.AlarmClassObjectToModify.RemoveNotificationActionAt(num2);
				}
			}
		}
		if (_oldAlarmNotificationActions != null)
		{
			int num3 = _oldAlarmNotificationActions.Length;
			if (0 < num3)
			{
				for (int i = 0; i < num3; i++)
				{
					_alarmClassObjectModel.AlarmClassObjectToModify.AddNotificationAction(_oldAlarmNotificationActions[i]);
				}
			}
		}
		return (object)(EditorPosition)3;
	}

	public object Redo()
	{
		//IL_000c: Unknown result type (might be due to invalid IL or missing references)
		//IL_001d: Unknown result type (might be due to invalid IL or missing references)
		//IL_0075: Unknown result type (might be due to invalid IL or missing references)
		//IL_007a: Unknown result type (might be due to invalid IL or missing references)
		//IL_0086: Unknown result type (might be due to invalid IL or missing references)
		//IL_00c8: Unknown result type (might be due to invalid IL or missing references)
		_alarmClassObjectModel.AlarmClassObjectToModify.AcknowledgeMethod = _newAcknowledgeMethod;
		_alarmClassObjectEditorModelListener.AcknowledgeMethodChanged(_newAcknowledgeMethod);
		_alarmClassObjectEditorModelListener.SetTableModel(_newAlarmNotificationTableModel);
		_alarmClassObjectEditorModelListener.SetTableModel(_newDisplayOptionsTableModel);
		_alarmClassObjectModel.SetTableModels(_newAlarmNotificationTableModel, _newDisplayOptionsTableModel);
		foreach (AlarmState key in _oldDisplayOptions.Keys)
		{
			_alarmClassObjectModel.AlarmClassObjectToModify.RemoveDisplayOptions(key);
		}
		foreach (KeyValuePair<AlarmState, IDisplayOptions> newDisplayOption in _newDisplayOptions)
		{
			_alarmClassObjectModel.AlarmClassObjectToModify.SetDisplayOptions(newDisplayOption.Key, newDisplayOption.Value);
		}
		if (_oldAlarmNotificationActions != null)
		{
			int num = _oldAlarmNotificationActions.Length;
			if (0 < num)
			{
				for (int num2 = num - 1; num2 >= 0; num2--)
				{
					_alarmClassObjectModel.AlarmClassObjectToModify.RemoveNotificationActionAt(num2);
				}
			}
		}
		if (_newAlarmNotificationActions != null)
		{
			int num3 = _newAlarmNotificationActions.Length;
			if (0 < num3)
			{
				for (int i = 0; i < num3; i++)
				{
					_alarmClassObjectModel.AlarmClassObjectToModify.AddNotificationAction(_newAlarmNotificationActions[i]);
				}
			}
		}
		return (object)(EditorPosition)3;
	}
}
