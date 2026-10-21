using _3S.CoDeSys.AlarmConfigurationEditors.AlarmClass.TableModels;
using _3S.CoDeSys.AlarmConfigurationObjects;
using _3S.CoDeSys.Core.Objects;

namespace _3S.CoDeSys.AlarmConfigurationEditors.AlarmClass.Actions.NotifiableDetails;

internal sealed class ChangeAdditionalParameterStructureTreeTableNodeAction : AbstractAction, IUndoableAction
{
	private AdditionalParameterStructureTreeTableNode _node;

	private int _iRow;

	private int _iRowCallNotifiable;

	private string _stOldRValue;

	private string _stNewRValue;

	private bool _bUndoRedoPossible;

	private EditorPosition _editorPosition;

	private IStructureComponentAssignment StructureComponentAssignmentToStore
	{
		get
		{
			IStructureComponentAssignment result = null;
			IAlarmNotifiable executable = _alarmClassObjectModel.AlarmClassObjectToModify.NotificationActions[_iRowCallNotifiable].Executable;
			ICallNotifiable val = (ICallNotifiable)(object)((executable is ICallNotifiable) ? executable : null);
			if (val != null)
			{
				IStructureComponentAssignment[] structureComponents = val.StructureComponents;
				if (structureComponents != null && _iRow < structureComponents.Length)
				{
					result = structureComponents[_iRow];
				}
			}
			return result;
		}
	}

	private IStructureComponentAssignment StructureComponentAssignmentInNode => _node.StructureComponentAssignment;

	public string Description => string.Format(Strings.ChangeAdditionalParameterStructureComponentsAssignmentAction_Description, _stOldRValue, _stNewRValue);

	internal ChangeAdditionalParameterStructureTreeTableNodeAction(AdditionalParameterStructureTreeTableNode node, int iRow, int iRowCallNotifiable, object value, IAlarmClassObjectModel alarmClassObjectModel, IAlarmClassObjectEditorModelListener alarmClassObjectEditorModelListener)
		: base(alarmClassObjectModel, alarmClassObjectEditorModelListener)
	{
		//IL_002f: Unknown result type (might be due to invalid IL or missing references)
		//IL_0034: Unknown result type (might be due to invalid IL or missing references)
		_node = node;
		_iRow = iRow;
		_iRowCallNotifiable = iRowCallNotifiable;
		_bUndoRedoPossible = false;
		_editorPosition = ((IEditorPositionCalculator)APEnvironment.EditorPositionCalculator).CalculateEditorPosition((EmbeddedSubelement)4, iRow, (byte)3);
		_stOldRValue = StructureComponentAssignmentInNode.RValue;
		if (value != null && value is string)
		{
			_stNewRValue = (string)value;
			_bUndoRedoPossible = true;
		}
	}

	public object Undo()
	{
		//IL_0007: Unknown result type (might be due to invalid IL or missing references)
		return SetRValue(_stOldRValue);
	}

	public object Redo()
	{
		//IL_0007: Unknown result type (might be due to invalid IL or missing references)
		return SetRValue(_stNewRValue);
	}

	private EditorPosition SetRValue(string stRValue)
	{
		//IL_0041: Unknown result type (might be due to invalid IL or missing references)
		if (_bUndoRedoPossible)
		{
			IStructureComponentAssignment structureComponentAssignmentInNode = StructureComponentAssignmentInNode;
			IStructureComponentAssignment structureComponentAssignmentToStore = StructureComponentAssignmentToStore;
			if (structureComponentAssignmentInNode != null)
			{
				structureComponentAssignmentInNode.RValue = stRValue;
			}
			if (structureComponentAssignmentToStore != null)
			{
				structureComponentAssignmentToStore.RValue = stRValue;
			}
			_alarmClassObjectModel.AdditionalParameterStructureTreeTableModel.RaiseChanged(_node);
		}
		return _editorPosition;
	}
}
