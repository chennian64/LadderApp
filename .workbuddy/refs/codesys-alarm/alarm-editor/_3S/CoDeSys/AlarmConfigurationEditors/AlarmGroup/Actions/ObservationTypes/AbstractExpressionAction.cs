using _3S.CoDeSys.AlarmConfigurationEditors.AlarmGroup.TableModels;

namespace _3S.CoDeSys.AlarmConfigurationEditors.AlarmGroup.Actions.ObservationTypes;

internal abstract class AbstractExpressionAction : AbstractObservationTypeAction
{
	protected string _stOldExpression;

	protected string _stNewExpression;

	protected override object OldValue => _stOldExpression;

	protected override object NewValue => _stNewExpression;

	protected AbstractExpressionAction(AlarmTreeTableNode node, object value, IAlarmGroupObjectModel alarmGroupObjectModel, IAlarmGroupObjectEditorModelListener alarmGroupObjectEditorModelListener)
		: base(node, value, alarmGroupObjectModel, alarmGroupObjectEditorModelListener)
	{
	}
}
