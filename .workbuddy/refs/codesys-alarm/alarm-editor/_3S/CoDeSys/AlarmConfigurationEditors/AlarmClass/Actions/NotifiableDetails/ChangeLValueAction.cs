using _3S.CoDeSys.AlarmConfigurationEditors.AlarmClass.TableModels;
using _3S.CoDeSys.AlarmConfigurationObjects;

namespace _3S.CoDeSys.AlarmConfigurationEditors.AlarmClass.Actions.NotifiableDetails;

internal sealed class ChangeLValueAction : ChangeVariableNotifiableAction
{
	public override string Description => string.Format(Strings.ChangeLValueAction_Description, _stOldValue, _stNewValue);

	internal ChangeLValueAction(AlarmNotificationTreeTableNode node, int iRow, string stLValue, IAlarmClassObjectModel alarmClassObjectModel, IAlarmClassObjectEditorModelListener alarmClassObjectEditorModelListener)
		: base(node, iRow, stLValue, alarmClassObjectModel, alarmClassObjectEditorModelListener)
	{
		//IL_0010: Unknown result type (might be due to invalid IL or missing references)
		_editorPosition = (EditorPosition)8;
	}

	protected override void SetValue(IVariableNotifiable variableNotifiable, string stValue)
	{
		variableNotifiable.LValue = stValue;
	}

	protected override void NotifyPresentationLayer(string stValue)
	{
		_alarmClassObjectEditorModelListener.LValueChanged(stValue);
	}

	protected override string GetOldValue(IVariableNotifiable variableNotifiable)
	{
		return variableNotifiable.LValue;
	}
}
