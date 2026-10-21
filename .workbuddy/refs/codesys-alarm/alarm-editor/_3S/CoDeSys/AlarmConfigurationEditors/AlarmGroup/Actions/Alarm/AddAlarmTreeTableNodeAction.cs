using _3S.CoDeSys.AlarmConfigurationEditors.AlarmGroup.TableModels;
using _3S.CoDeSys.AlarmConfigurationEditors.AlarmGroup.Textlist;
using _3S.CoDeSys.AlarmConfigurationEditors.Common;
using _3S.CoDeSys.AlarmConfigurationObjects;
using _3S.CoDeSys.Core.Objects;

namespace _3S.CoDeSys.AlarmConfigurationEditors.AlarmGroup.Actions.Alarm;

internal sealed class AddAlarmTreeTableNodeAction : AbstractAlarmTreeTableNodeAction, IUndoableAction
{
	private const int DEFAULT_MESSAGE = 0;

	private IAlarm _newAlarm;

	private string[] _stNewIDs;

	private bool[] _bNewIdsAlreadyExist;

	private AlarmTreeTableNode[] _nodesBeforeAdd;

	public string Description => Strings.AddAlarmTreeTableNodeAction_Description;

	internal AddAlarmTreeTableNodeAction(AlarmTreeTableNode node, int iCol, object value, IAlarmGroupObjectModel alarmGroupObjectModel, IAlarmGroupObjectEditorModelListener alarmGroupObjectEditorModelListener)
		: base(node, iCol, alarmGroupObjectModel, alarmGroupObjectEditorModelListener)
	{
		//IL_0043: Unknown result type (might be due to invalid IL or missing references)
		if (!(value is IObservationType))
		{
			return;
		}
		int countMessages = alarmGroupObjectModel.CountMessages;
		_nodesBeforeAdd = alarmGroupObjectModel.AlarmTreeTableModel.Nodes;
		_newAlarm = APEnvironment.CreateAlarm();
		_newAlarm.ObservationType = ((IObservationType)value).NewInstance;
		UpdateAlarmIDGenerator();
		_stNewIDs = new string[countMessages];
		_bNewIdsAlreadyExist = new bool[countMessages];
		_stNewIDs[0] = string.Empty + alarmGroupObjectModel.AlarmIDGenerator.GetNext(true);
		_newAlarm.ID = _stNewIDs[0];
		_bNewIdsAlreadyExist[0] = alarmGroupObjectModel.TextListAdapter.ContainsId(_stNewIDs[0]);
		int countLatchVariables = alarmGroupObjectModel.CountLatchVariables;
		IAlarm newAlarm = _newAlarm;
		IAlarm3 val = (IAlarm3)(object)((newAlarm is IAlarm3) ? newAlarm : null);
		if (val != null)
		{
			for (int i = 3; i <= countLatchVariables; i++)
			{
				val.AddLatchVariable();
			}
			for (int j = 2; j <= countMessages; j++)
			{
				int num = j - 1;
				string additionalTextID = Utils.GetAdditionalTextID((IAlarm)(object)val, j);
				_stNewIDs[num] = additionalTextID;
				_bNewIdsAlreadyExist[num] = alarmGroupObjectModel.TextListAdapter.ContainsId(additionalTextID);
				val.AddMessage();
				val.SetMessageID(j, additionalTextID);
			}
		}
		_bUndoRedoPossible = true;
	}

	public object Undo()
	{
		//IL_00eb: Unknown result type (might be due to invalid IL or missing references)
		_alarmGroupObjectModel.AlarmTreeTableModel.RestoreOrder(_nodesBeforeAdd);
		int index = _node.GetIndex(_node);
		int rowCount = _alarmGroupObjectModel.AlarmTreeTableModel.RowCount;
		if (_bUndoRedoPossible && 0 <= index && index == rowCount - 2)
		{
			try
			{
				for (int i = 0; i < _bNewIdsAlreadyExist.Length; i++)
				{
					if (!_bNewIdsAlreadyExist[i])
					{
						_alarmGroupObjectModel.TextListAdapter.RemoveId(_stNewIDs[i]);
					}
				}
				_node.Alarm = null;
				_alarmGroupObjectModel.AlarmTreeTableModel.DeleteRow(index + 1);
				_alarmGroupObjectModel.AlarmTreeTableModel.EnsureEmptyNode();
				_alarmGroupObjectModel.AlarmGroupObjectToModify.RemoveAlarm(_newAlarm);
				_alarmGroupObjectModel.AlarmTreeTableModel.RaiseChanged(_node);
			}
			catch (NonEditableTextListException)
			{
			}
		}
		return base.EditorPosition;
	}

	public object Redo()
	{
		//IL_0094: Unknown result type (might be due to invalid IL or missing references)
		if (_bUndoRedoPossible)
		{
			try
			{
				for (int i = 0; i < _bNewIdsAlreadyExist.Length; i++)
				{
					if (!_bNewIdsAlreadyExist[i])
					{
						_alarmGroupObjectModel.TextListAdapter.AddId(_stNewIDs[i]);
					}
				}
				_node.Alarm = _newAlarm;
				_alarmGroupObjectModel.AlarmTreeTableModel.EnsureEmptyNode();
				_alarmGroupObjectModel.AlarmGroupObjectToModify.AddAlarm(_newAlarm);
				_alarmGroupObjectModel.AlarmTreeTableModel.RaiseChanged(_node);
			}
			catch (NonEditableTextListException)
			{
			}
		}
		return base.EditorPosition;
	}
}
