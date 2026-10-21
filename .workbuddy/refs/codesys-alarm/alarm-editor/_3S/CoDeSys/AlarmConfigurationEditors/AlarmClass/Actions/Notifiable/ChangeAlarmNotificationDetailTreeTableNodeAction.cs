using _3S.CoDeSys.AlarmConfigurationEditors.AlarmClass.Actions.NotifiableDetails;
using _3S.CoDeSys.AlarmConfigurationEditors.AlarmClass.TableModels;
using _3S.CoDeSys.AlarmConfigurationObjects;
using _3S.CoDeSys.Core.LanguageModel;
using _3S.CoDeSys.Core.Objects;

namespace _3S.CoDeSys.AlarmConfigurationEditors.AlarmClass.Actions.Notifiable;

internal sealed class ChangeAlarmNotificationDetailTreeTableNodeAction : AbstractAlarmNotificationTreeTableNodeAction, IUndoableAction
{
	private string _stNewDetails;

	private string _stOldDetails;

	private static IAlarmNotifiable[] s_possibleAlarmNotifiables;

	private static int s_IndexExecuteNotifiable;

	private static int s_IndexVariableNotifiable;

	internal static IAlarmNotifiable VariableNotifiable
	{
		get
		{
			IAlarmNotifiable result = null;
			if (0 <= s_IndexVariableNotifiable)
			{
				result = s_possibleAlarmNotifiables[s_IndexVariableNotifiable];
			}
			return result;
		}
	}

	public string Description => string.Format(Strings.ChangeAlarmNotificationDetailsTreeTableNodeAction_Description, _stOldDetails, _stNewDetails);

	static ChangeAlarmNotificationDetailTreeTableNodeAction()
	{
		s_possibleAlarmNotifiables = APEnvironment.CreateAlarmNotifiableFactory().SupportedInstances;
		s_IndexExecuteNotifiable = -1;
		s_IndexVariableNotifiable = -1;
		for (int i = 0; i < s_possibleAlarmNotifiables.Length; i++)
		{
			if (s_possibleAlarmNotifiables[i] is IExecuteNotifiable)
			{
				s_IndexExecuteNotifiable = i;
			}
			else if (s_possibleAlarmNotifiables[i] is IVariableNotifiable)
			{
				s_IndexVariableNotifiable = i;
			}
		}
	}

	internal static IUndoableAction CreateAction(AlarmNotificationTreeTableNode node, int iRow, int iCol, object value, IAlarmClassObjectModel alarmGroupObjectModel, IAlarmClassObjectEditorModelListener alarmGroupObjectEditorModelListener)
	{
		IUndoableAction result = null;
		string text = value as string;
		string text2 = string.Empty;
		try
		{
			text2 = ((IConfigurable)node.AlarmNotificationAction.Executable).Details;
		}
		catch (IncompleteConfigurationException)
		{
		}
		if (((!string.IsNullOrEmpty(text2) && string.IsNullOrEmpty(text)) || (string.IsNullOrEmpty(text2) && !string.IsNullOrEmpty(text)) || (!string.IsNullOrEmpty(text2) && !string.IsNullOrEmpty(text) && !text.Equals(text2))) && alarmGroupObjectModel.AlarmClassObjectToModify != null)
		{
			result = (IUndoableAction)(object)new ChangeAlarmNotificationDetailTreeTableNodeAction(node, iRow, iCol, text2, text, alarmGroupObjectModel, alarmGroupObjectEditorModelListener);
		}
		return result;
	}

	private ChangeAlarmNotificationDetailTreeTableNodeAction(AlarmNotificationTreeTableNode node, int iRow, int iCol, string stOldDetails, string stNewDetails, IAlarmClassObjectModel alarmClassObjectModel, IAlarmClassObjectEditorModelListener alarmClassObjectEditorModelListener)
		: base(node, iRow, iCol, null, alarmClassObjectModel, alarmClassObjectEditorModelListener)
	{
		_stNewDetails = stNewDetails;
		_stOldDetails = stOldDetails;
	}

	public object Undo()
	{
		//IL_0007: Unknown result type (might be due to invalid IL or missing references)
		return ApplyDetails(_stOldDetails);
	}

	public object Redo()
	{
		//IL_0007: Unknown result type (might be due to invalid IL or missing references)
		return ApplyDetails(_stNewDetails);
	}

	private EditorPosition ApplyDetails(string stDetail)
	{
		//IL_0108: Unknown result type (might be due to invalid IL or missing references)
		//IL_0101: Unknown result type (might be due to invalid IL or missing references)
		IAlarmNotificationAction alarmNotificationAction = _node.AlarmNotificationAction;
		IAlarmNotificationAction val = _alarmClassObjectModel.AlarmClassObjectToModify.NotificationActions[_iRow];
		IAlarmNotifiable executable = alarmNotificationAction.Executable;
		IAlarmNotifiable2 val2 = (IAlarmNotifiable2)(object)((executable is IAlarmNotifiable2) ? executable : null);
		if (val2 != null)
		{
			if (val2.DeriveConfiguration(stDetail))
			{
				IAlarmNotifiable executable2 = val.Executable;
				val2 = (IAlarmNotifiable2)(object)((executable2 is IAlarmNotifiable2) ? executable2 : null);
				if (val2 != null && val2.DeriveConfiguration(stDetail))
				{
					_alarmClassObjectModel.AlarmNotificationTreeTableModel.RaiseChanged(_node);
					_alarmClassObjectModel.HandleAlarmNotifableChanged((IAlarmNotifiable)(object)val2);
					ICallNotifiable val3 = (ICallNotifiable)(object)((val2 is ICallNotifiable) ? val2 : null);
					if (val3 != null)
					{
						IStructureComponentAssignment[] structureComponentAssignments = null;
						string stAdditionalParameterStructure = null;
						_alarmClassObjectModel.ShowParameterStructure(val3, stDetail, _iRow, out structureComponentAssignments, out stAdditionalParameterStructure);
						IUndoableAction undoableAction = (IUndoableAction)(object)new ChangeFbInstanceNotifiableAction(_node, _iRow, stDetail, stAdditionalParameterStructure, structureComponentAssignments, _alarmClassObjectModel, _alarmClassObjectEditorModelListener);
						_alarmClassObjectModel.ExecuteUndoableAction(undoableAction);
					}
				}
			}
			else
			{
				IAlarmNotifiable val4 = FindSuitableInstance(stDetail);
				val.Executable = val4.NewInstance;
				alarmNotificationAction.Executable = val4.NewInstance;
				ApplyDetails(stDetail);
			}
		}
		return _editorPosition;
	}

	private IAlarmNotifiable FindSuitableInstance(string stDetail)
	{
		IAlarmNotifiable result = null;
		IScanner val = ((ILanguageModelManager)APEnvironment.LanguageModelMgr).CreateScanner(stDetail, false, false, false, false);
		IParser obj = ((ILanguageModelManager)APEnvironment.LanguageModelMgr).CreateParser(val);
		IExpression val2 = ((IParser2)((obj is IParser2) ? obj : null)).ParseExpression();
		bool flag = false;
		int num = 0;
		while (!flag && num < s_possibleAlarmNotifiables.Length)
		{
			IAlarmNotifiable obj2 = s_possibleAlarmNotifiables[num];
			IAlarmNotifiable2 val3 = (IAlarmNotifiable2)(object)((obj2 is IAlarmNotifiable2) ? obj2 : null);
			if (val3 != null)
			{
				if (val3.IsSupportedExpression(val2) && num != s_IndexExecuteNotifiable)
				{
					flag = true;
					result = (IAlarmNotifiable)(object)val3;
				}
				else
				{
					num++;
				}
			}
		}
		if (!flag)
		{
			result = s_possibleAlarmNotifiables[s_IndexExecuteNotifiable];
		}
		return result;
	}
}
