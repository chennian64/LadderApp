using _3S.CoDeSys.AlarmConfigurationEditors.AlarmClass.TableModels;
using _3S.CoDeSys.AlarmConfigurationObjects;

namespace _3S.CoDeSys.AlarmConfigurationEditors.AlarmClass.Actions.DisplayOptions;

internal abstract class AbstractDisplayOptionsTreeTableNodeAction : AbstractAction
{
	protected DisplayOptionsTreeTableNode _node;

	protected int _iRow;

	protected int _iCol;

	protected AlarmState _state;

	protected bool _bUndoRedoPossible;

	protected EditorPosition _editorPosition;

	protected IDisplayOptions DisplayOptionsToStore
	{
		get
		{
			//IL_000c: Unknown result type (might be due to invalid IL or missing references)
			//IL_002c: Unknown result type (might be due to invalid IL or missing references)
			IDisplayOptions val = _alarmClassObjectModel.AlarmClassObjectToModify.GetDisplayOptions(_state);
			if (val == null)
			{
				val = APEnvironment.CreateDisplayOptions();
				_alarmClassObjectModel.AlarmClassObjectToModify.SetDisplayOptions(_state, val);
			}
			return val;
		}
	}

	protected IDisplayOptions DisplayOptionsInNode
	{
		get
		{
			IDisplayOptions val = _node.DisplayOptions;
			if (val == null)
			{
				val = APEnvironment.CreateDisplayOptions();
				_node.DisplayOptions = val;
			}
			return val;
		}
	}

	protected AbstractDisplayOptionsTreeTableNodeAction(DisplayOptionsTreeTableNode node, int iRow, int iCol, object value, IAlarmClassObjectModel alarmClassObjectModel, IAlarmClassObjectEditorModelListener alarmClassObjectEditorModelListener)
		: base(alarmClassObjectModel, alarmClassObjectEditorModelListener)
	{
		//IL_0021: Unknown result type (might be due to invalid IL or missing references)
		//IL_0026: Unknown result type (might be due to invalid IL or missing references)
		//IL_003c: Unknown result type (might be due to invalid IL or missing references)
		//IL_0041: Unknown result type (might be due to invalid IL or missing references)
		_node = node;
		_iRow = iRow;
		_iCol = iCol;
		_state = node.State;
		_bUndoRedoPossible = false;
		_editorPosition = ((IEditorPositionCalculator)APEnvironment.EditorPositionCalculator).CalculateEditorPosition((EmbeddedSubelement)2, iRow, (byte)iCol);
	}
}
