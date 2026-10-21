using _3S.CoDeSys.AlarmConfigurationEditors.AlarmGroup.TableModels;

namespace _3S.CoDeSys.AlarmConfigurationEditors.AlarmGroup.Actions.ObservationTypes;

internal abstract class AbstractComparisonAction : AbstractObservationTypeAction
{
	protected OperatorAdapter _oldOperator;

	protected OperatorAdapter _newOperator;

	protected override object OldValue => _oldOperator;

	protected override object NewValue => _newOperator;

	protected AbstractComparisonAction(AlarmTreeTableNode node, object value, IAlarmGroupObjectModel alarmGroupObjectModel, IAlarmGroupObjectEditorModelListener alarmGroupObjectEditorModelListener)
		: base(node, value, alarmGroupObjectModel, alarmGroupObjectEditorModelListener)
	{
	}
}
