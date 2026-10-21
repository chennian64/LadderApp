using System.Text;
using _3S.CoDeSys.AlarmConfigurationEditors.AlarmClass.Actions.Notifiable;
using _3S.CoDeSys.AlarmConfigurationEditors.AlarmClass.TableModels;
using _3S.CoDeSys.AlarmConfigurationObjects;
using _3S.CoDeSys.Core.Objects;

namespace _3S.CoDeSys.AlarmConfigurationEditors.AlarmClass.Actions.NotifiableDetails;

internal sealed class ChangeParametersNotifiableAction : AbstractAlarmNotificationTreeTableNodeAction, IUndoableAction
{
	private string _stOldParameters;

	private string _stNewParameters;

	public string Description => string.Format(Strings.ChangeParametersAction_Description, _stOldParameters, _stNewParameters);

	internal ChangeParametersNotifiableAction(AlarmNotificationTreeTableNode node, int iRow, string stParameters, IAlarmClassObjectModel alarmClassObjectModel, IAlarmClassObjectEditorModelListener alarmClassObjectEditorModelListener)
		: base(node, iRow, 0, stParameters, alarmClassObjectModel, alarmClassObjectEditorModelListener)
	{
		//IL_003e: Unknown result type (might be due to invalid IL or missing references)
		//IL_0044: Expected O, but got Unknown
		IAlarmNotificationAction val = alarmClassObjectModel.AlarmClassObjectToModify.NotificationActions[iRow];
		_stNewParameters = stParameters;
		if (val.Executable is IExecuteNotifiable)
		{
			_bUndoRedoPossible = true;
			IExecuteNotifiable val2 = (IExecuteNotifiable)val.Executable;
			_stOldParameters = ToString(val2.Parameters);
		}
	}

	public object Undo()
	{
		if (_bUndoRedoPossible)
		{
			IAlarmNotificationAction alarmNotificationAction = _node.AlarmNotificationAction;
			IAlarmNotificationAction val = _alarmClassObjectModel.AlarmClassObjectToModify.NotificationActions[_iRow];
			SetParameters(alarmNotificationAction.Executable, _stOldParameters);
			SetParameters(val.Executable, _stOldParameters);
			_alarmClassObjectModel.AlarmNotificationTreeTableModel.RaiseChanged(_node);
			_alarmClassObjectEditorModelListener.ParametersChanged(_stOldParameters);
		}
		return (object)(EditorPosition)7;
	}

	public object Redo()
	{
		if (_bUndoRedoPossible)
		{
			IAlarmNotificationAction alarmNotificationAction = _node.AlarmNotificationAction;
			IAlarmNotificationAction val = _alarmClassObjectModel.AlarmClassObjectToModify.NotificationActions[_iRow];
			SetParameters(alarmNotificationAction.Executable, _stNewParameters);
			SetParameters(val.Executable, _stNewParameters);
			_alarmClassObjectModel.AlarmNotificationTreeTableModel.RaiseChanged(_node);
			_alarmClassObjectEditorModelListener.ParametersChanged(_stNewParameters);
		}
		return (object)(EditorPosition)7;
	}

	private void SetParameters(IAlarmNotifiable alarmNotifiable, string stParameters)
	{
		//IL_0009: Unknown result type (might be due to invalid IL or missing references)
		if (alarmNotifiable is IExecuteNotifiable)
		{
			((IExecuteNotifiable)alarmNotifiable).Parameters = FromString(stParameters);
		}
	}

	internal static string ToString(string[] stParameters)
	{
		StringBuilder stringBuilder = new StringBuilder();
		if (stParameters != null)
		{
			for (int i = 0; i < stParameters.Length; i++)
			{
				if (0 < i)
				{
					stringBuilder.Append(" ");
				}
				stringBuilder.Append(stParameters[i]);
			}
		}
		return stringBuilder.ToString();
	}

	internal static string[] FromString(string stParameter)
	{
		return stParameter.Split(' ', '\t', '\r', '\n');
	}
}
