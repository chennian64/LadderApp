using _3S.CoDeSys.AlarmConfigurationEditors.AlarmGroup.TableModels;
using _3S.CoDeSys.AlarmConfigurationObjects;

namespace _3S.CoDeSys.AlarmConfigurationEditors.AlarmGroup.Actions.Alarm;

internal abstract class AbstractAlarmTreeTableNodeAction : AbstractAction
{
	protected AlarmTreeTableNode _node;

	private int _iCol;

	protected bool _bUndoRedoPossible;

	private EditorPosition _editorPosition;

	protected EditorPosition EditorPosition
	{
		get
		{
			//IL_0001: Unknown result type (might be due to invalid IL or missing references)
			//IL_0009: Unknown result type (might be due to invalid IL or missing references)
			//IL_0042: Unknown result type (might be due to invalid IL or missing references)
			if ((int)_editorPosition != 0)
			{
				return _editorPosition;
			}
			int num = 0;
			if (_node.Alarm != null)
			{
				num = _node.Alarm.ID.GetHashCode();
			}
			return ((IEditorPositionCalculator)APEnvironment.EditorPositionCalculator).CalculateEditorPosition((EmbeddedSubelement)3, num, (byte)_iCol);
		}
		set
		{
			//IL_0001: Unknown result type (might be due to invalid IL or missing references)
			//IL_0002: Unknown result type (might be due to invalid IL or missing references)
			_editorPosition = value;
		}
	}

	protected AbstractAlarmTreeTableNodeAction(AlarmTreeTableNode node, int iCol, IAlarmGroupObjectModel alarmGroupObjectModel, IAlarmGroupObjectEditorModelListener alarmGroupObjectEditorModelListener)
		: base(alarmGroupObjectModel, alarmGroupObjectEditorModelListener)
	{
		//IL_0021: Unknown result type (might be due to invalid IL or missing references)
		_node = node;
		_iCol = iCol;
		_bUndoRedoPossible = false;
		_editorPosition = (EditorPosition)0;
	}
}
