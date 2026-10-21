using _3S.CoDeSys.AlarmConfigurationEditors.AlarmClass.TableModels;
using _3S.CoDeSys.AlarmConfigurationObjects;

namespace _3S.CoDeSys.AlarmConfigurationEditors.AlarmClass.Actions.Notifiable;

internal abstract class AbstractAlarmNotificationTreeTableNodeAction : AbstractAction
{
	protected AlarmNotificationTreeTableNode _node;

	protected int _iRow;

	protected int _iCol;

	protected bool _bUndoRedoPossible;

	protected EditorPosition _editorPosition;

	protected AbstractAlarmNotificationTreeTableNodeAction(AlarmNotificationTreeTableNode node, int iRow, int iCol, object value, IAlarmClassObjectModel alarmClassObjectModel, IAlarmClassObjectEditorModelListener alarmClassObjectEditorModelListener)
		: base(alarmClassObjectModel, alarmClassObjectEditorModelListener)
	{
		//IL_0030: Unknown result type (might be due to invalid IL or missing references)
		//IL_0035: Unknown result type (might be due to invalid IL or missing references)
		_node = node;
		_iRow = iRow;
		_iCol = iCol;
		_bUndoRedoPossible = false;
		_editorPosition = ((IEditorPositionCalculator)APEnvironment.EditorPositionCalculator).CalculateEditorPosition((EmbeddedSubelement)1, iRow, (byte)iCol);
	}
}
