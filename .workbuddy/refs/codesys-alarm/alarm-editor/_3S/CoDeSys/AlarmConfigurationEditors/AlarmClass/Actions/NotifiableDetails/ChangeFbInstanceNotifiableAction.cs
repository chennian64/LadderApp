using System;
using _3S.CoDeSys.AlarmConfigurationEditors.AlarmClass.Actions.Notifiable;
using _3S.CoDeSys.AlarmConfigurationEditors.AlarmClass.TableModels;
using _3S.CoDeSys.AlarmConfigurationObjects;
using _3S.CoDeSys.Core.Objects;

namespace _3S.CoDeSys.AlarmConfigurationEditors.AlarmClass.Actions.NotifiableDetails;

internal sealed class ChangeFbInstanceNotifiableAction : AbstractAlarmNotificationTreeTableNodeAction, IUndoableAction
{
	private string _stOldFbInstance;

	private string _stOldAdditionalParameterStructure;

	private IStructureComponentAssignment[] _oldStructureComponents;

	private string _stNewFbInstance;

	private string _stNewAdditionalParameterStructure;

	private IStructureComponentAssignment[] _newStructureComponents;

	public string Description => string.Format(Strings.ChangeFunctionblockAction_Description, _stOldFbInstance, _stNewFbInstance);

	internal ChangeFbInstanceNotifiableAction(AlarmNotificationTreeTableNode node, int iRow, string stFbInstance, string stNewAdditionalParameterStructure, IStructureComponentAssignment[] newStructureComponents, IAlarmClassObjectModel alarmClassObjectModel, IAlarmClassObjectEditorModelListener alarmClassObjectEditorModelListener)
		: base(node, iRow, 0, stFbInstance, alarmClassObjectModel, alarmClassObjectEditorModelListener)
	{
		//IL_004e: Unknown result type (might be due to invalid IL or missing references)
		//IL_0054: Expected O, but got Unknown
		//IL_00a1: Unknown result type (might be due to invalid IL or missing references)
		//IL_00a7: Expected O, but got Unknown
		IAlarmNotificationAction val = alarmClassObjectModel.AlarmClassObjectToModify.NotificationActions[iRow];
		_stNewFbInstance = stFbInstance;
		_stNewAdditionalParameterStructure = stNewAdditionalParameterStructure;
		_newStructureComponents = newStructureComponents;
		if (!(val.Executable is ICallNotifiable))
		{
			return;
		}
		_bUndoRedoPossible = true;
		ICallNotifiable val2 = (ICallNotifiable)val.Executable;
		_stOldFbInstance = val2.FunctionblockInstance;
		_stOldAdditionalParameterStructure = val2.AdditionalParameterStructure;
		if (val2.StructureComponents != null)
		{
			int num = val2.StructureComponents.Length;
			_oldStructureComponents = (IStructureComponentAssignment[])(object)new IStructureComponentAssignment[num];
			for (int i = 0; i < num; i++)
			{
				_oldStructureComponents[i] = (IStructureComponentAssignment)((ICloneable)val2.StructureComponents[i]).Clone();
			}
		}
	}

	public object Undo()
	{
		//IL_0013: Unknown result type (might be due to invalid IL or missing references)
		return SetFbInstance(_stOldFbInstance, _stOldAdditionalParameterStructure, _oldStructureComponents);
	}

	public object Redo()
	{
		//IL_0013: Unknown result type (might be due to invalid IL or missing references)
		return SetFbInstance(_stNewFbInstance, _stNewAdditionalParameterStructure, _newStructureComponents);
	}

	private EditorPosition SetFbInstance(string stFbInstance, string stAdditionalParameterStructure, IStructureComponentAssignment[] structureComponents)
	{
		if (_bUndoRedoPossible)
		{
			IAlarmNotificationAction alarmNotificationAction = _node.AlarmNotificationAction;
			IAlarmNotificationAction val = _alarmClassObjectModel.AlarmClassObjectToModify.NotificationActions[_iRow];
			SetFbInstance(alarmNotificationAction.Executable, stFbInstance, stAdditionalParameterStructure, structureComponents);
			SetFbInstance(val.Executable, stFbInstance, stAdditionalParameterStructure, structureComponents);
			_alarmClassObjectModel.AlarmNotificationTreeTableModel.RaiseChanged(_node);
			_alarmClassObjectEditorModelListener.FunctionblockInstanceChanged(stFbInstance);
			_alarmClassObjectEditorModelListener.AdditionalParameterStructureChanged(stAdditionalParameterStructure);
			_alarmClassObjectModel.AdditionalParameterStructureTreeTableModel.SetStructureComponentAssignments(structureComponents);
			_alarmClassObjectEditorModelListener.SetTableModel(_alarmClassObjectModel.AdditionalParameterStructureTreeTableModel);
		}
		return (EditorPosition)10;
	}

	private void SetFbInstance(IAlarmNotifiable alarmNotifiable, string stFbInstance, string stAdditionalParameterStructure, IStructureComponentAssignment[] structureComponents)
	{
		//IL_0009: Unknown result type (might be due to invalid IL or missing references)
		//IL_000e: Unknown result type (might be due to invalid IL or missing references)
		//IL_0015: Unknown result type (might be due to invalid IL or missing references)
		if (alarmNotifiable is ICallNotifiable)
		{
			ICallNotifiable val = (ICallNotifiable)alarmNotifiable;
			val.FunctionblockInstance = stFbInstance;
			val.AdditionalParameterStructure = stAdditionalParameterStructure;
			val.StructureComponents = structureComponents;
		}
	}
}
