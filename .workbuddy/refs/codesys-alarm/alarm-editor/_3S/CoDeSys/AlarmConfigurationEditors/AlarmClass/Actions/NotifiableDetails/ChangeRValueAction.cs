using _3S.CoDeSys.AlarmConfigurationEditors.AlarmClass.TableModels;
using _3S.CoDeSys.AlarmConfigurationObjects;

namespace _3S.CoDeSys.AlarmConfigurationEditors.AlarmClass.Actions.NotifiableDetails;

internal sealed class ChangeRValueAction : ChangeVariableNotifiableAction
{
	public override string Description => string.Format(Strings.ChangeRValueAction_Description, _stOldValue, _stNewValue);

	internal ChangeRValueAction(AlarmNotificationTreeTableNode node, int iRow, string stRValue, IAlarmClassObjectModel alarmClassObjectModel, IAlarmClassObjectEditorModelListener alarmClassObjectEditorModelListener)
		: base(node, iRow, stRValue, alarmClassObjectModel, alarmClassObjectEditorModelListener)
	{
		//IL_0011: Unknown result type (might be due to invalid IL or missing references)
		_editorPosition = (EditorPosition)9;
	}

	protected override void SetValue(IVariableNotifiable variableNotifiable, string stValue)
	{
		variableNotifiable.RValue = stValue;
	}

	protected override void NotifyPresentationLayer(string stValue)
	{
		_alarmClassObjectEditorModelListener.RValueChanged(stValue);
	}

	protected override string GetOldValue(IVariableNotifiable variableNotifiable)
	{
		return variableNotifiable.RValue;
	}
}
