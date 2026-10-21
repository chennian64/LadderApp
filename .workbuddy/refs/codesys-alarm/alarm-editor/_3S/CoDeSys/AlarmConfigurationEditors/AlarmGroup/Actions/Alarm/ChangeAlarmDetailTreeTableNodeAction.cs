using System;
using _3S.CoDeSys.AlarmConfigurationEditors.AlarmGroup.TableModels;
using _3S.CoDeSys.AlarmConfigurationObjects;
using _3S.CoDeSys.Core.LanguageModel;
using _3S.CoDeSys.Core.Objects;

namespace _3S.CoDeSys.AlarmConfigurationEditors.AlarmGroup.Actions.Alarm;

internal sealed class ChangeAlarmDetailTreeTableNodeAction : AbstractAlarmTreeTableNodeAction, IUndoableAction
{
	private string _stNewDetails;

	private string _stOldDetails;

	private static IObservationType[] s_possibleObservationTypes;

	private static int s_IndexDigitalObservation;

	internal static IObservationType DigitalObservation
	{
		get
		{
			IObservationType result = null;
			if (0 <= s_IndexDigitalObservation)
			{
				result = s_possibleObservationTypes[s_IndexDigitalObservation];
			}
			return result;
		}
	}

	public string Description => string.Format(Strings.ChangeAlarmDetailsTreeTableNodeAction_Description, _stOldDetails, _stNewDetails);

	static ChangeAlarmDetailTreeTableNodeAction()
	{
		s_possibleObservationTypes = APEnvironment.CreateObservationTypeFactory().SupportedInstances;
		s_IndexDigitalObservation = -1;
		bool flag = false;
		int num = 0;
		while (!flag && num < s_possibleObservationTypes.Length)
		{
			flag = s_possibleObservationTypes[num] is IDigitalObservation;
			if (flag)
			{
				s_IndexDigitalObservation = num;
			}
			else
			{
				num++;
			}
		}
	}

	internal static IUndoableAction CreateAction(AlarmTreeTableNode node, int iCol, object value, IAlarmGroupObjectModel alarmGroupObjectModel, IAlarmGroupObjectEditorModelListener alarmGroupObjectEditorModelListener)
	{
		IUndoableAction result = null;
		string text = value as string;
		string text2 = string.Empty;
		try
		{
			text2 = ((IConfigurable)node.Alarm.ObservationType).Details;
		}
		catch (IncompleteConfigurationException)
		{
		}
		if (((!string.IsNullOrEmpty(text2) && string.IsNullOrEmpty(text)) || (string.IsNullOrEmpty(text2) && !string.IsNullOrEmpty(text)) || (!string.IsNullOrEmpty(text2) && !string.IsNullOrEmpty(text) && !text.Equals(text2))) && alarmGroupObjectModel.AlarmGroupObjectToModify != null)
		{
			result = (IUndoableAction)(object)new ChangeAlarmDetailTreeTableNodeAction(node, iCol, text2, text, alarmGroupObjectModel, alarmGroupObjectEditorModelListener);
		}
		return result;
	}

	private ChangeAlarmDetailTreeTableNodeAction(AlarmTreeTableNode node, int iCol, string stOldDetails, string stNewDetails, IAlarmGroupObjectModel alarmGroupObjectModel, IAlarmGroupObjectEditorModelListener alarmGroupObjectEditorModelListener)
		: base(node, iCol, alarmGroupObjectModel, alarmGroupObjectEditorModelListener)
	{
		_stNewDetails = stNewDetails;
		_stOldDetails = stOldDetails;
	}

	public object Undo()
	{
		//IL_000c: Unknown result type (might be due to invalid IL or missing references)
		bool bInvalidExpression = false;
		return ApplyDetails(_stOldDetails, bWithinRecursiveCall: false, out bInvalidExpression);
	}

	public object Redo()
	{
		//IL_000c: Unknown result type (might be due to invalid IL or missing references)
		bool bInvalidExpression = false;
		return ApplyDetails(_stNewDetails, bWithinRecursiveCall: false, out bInvalidExpression);
	}

	private EditorPosition ApplyDetails(string stDetail, bool bWithinRecursiveCall, out bool bInvalidExpression)
	{
		//IL_027c: Unknown result type (might be due to invalid IL or missing references)
		//IL_0096: Unknown result type (might be due to invalid IL or missing references)
		//IL_024a: Unknown result type (might be due to invalid IL or missing references)
		//IL_00c6: Unknown result type (might be due to invalid IL or missing references)
		//IL_00ec: Unknown result type (might be due to invalid IL or missing references)
		//IL_00f2: Unknown result type (might be due to invalid IL or missing references)
		//IL_0124: Unknown result type (might be due to invalid IL or missing references)
		//IL_014a: Unknown result type (might be due to invalid IL or missing references)
		//IL_0150: Unknown result type (might be due to invalid IL or missing references)
		//IL_0175: Unknown result type (might be due to invalid IL or missing references)
		//IL_019b: Unknown result type (might be due to invalid IL or missing references)
		//IL_01a1: Unknown result type (might be due to invalid IL or missing references)
		bInvalidExpression = false;
		IAlarm alarm = _alarmGroupObjectModel.AlarmGroupObjectToModify.GetAlarm(_node.Alarm.ID);
		IObservationType observationType = alarm.ObservationType;
		IExpressionObservation2 val = (IExpressionObservation2)(object)((observationType is IExpressionObservation2) ? observationType : null);
		if (val != null)
		{
			if (val.DeriveExpression(stDetail))
			{
				IObservationType observationType2 = _node.Alarm.ObservationType;
				val = (IExpressionObservation2)(object)((observationType2 is IExpressionObservation2) ? observationType2 : null);
				if (val != null && val.DeriveExpression(stDetail))
				{
					_alarmGroupObjectModel.AlarmTreeTableModel.RaiseChanged(_node);
					_alarmGroupObjectEditorModelListener.ObservedExpressionChanged(_node.Alarm.ObservationType.Type, ((IExpressionObservation)val).Expression);
					ISingleComparisonObservation val2 = (ISingleComparisonObservation)(object)((val is ISingleComparisonObservation) ? val : null);
					if (val2 != null)
					{
						_alarmGroupObjectEditorModelListener.CompareExpressionChanged(_node.Alarm.ObservationType.Type, val2.ExpressionToCompare);
						_alarmGroupObjectEditorModelListener.CompareOperatorChanged(_node.Alarm.ObservationType.Type, OperatorAdapter.CreateInstance(val2.Comparison));
					}
					IAreaObservation val3 = (IAreaObservation)(object)((val is IAreaObservation) ? val : null);
					if (val3 != null)
					{
						_alarmGroupObjectEditorModelListener.LowerBoundExpressionChanged(_node.Alarm.ObservationType.Type, val3.LowerBound);
						_alarmGroupObjectEditorModelListener.LowerBoundOperatorChanged(_node.Alarm.ObservationType.Type, OperatorAdapter.CreateInstance(val3.ComparisonLowerBound));
						_alarmGroupObjectEditorModelListener.UpperBoundExpressionChanged(_node.Alarm.ObservationType.Type, val3.UpperBound);
						_alarmGroupObjectEditorModelListener.UpperBoundOperatorChanged(_node.Alarm.ObservationType.Type, OperatorAdapter.CreateInstance(val3.ComparisonUpperBound));
					}
				}
			}
			else
			{
				IExpressionObservation val4 = null;
				if (!bWithinRecursiveCall)
				{
					IExpression expression = null;
					bool bOperatorExpression = false;
					val4 = FindSuitableInstance(stDetail, out expression, out bOperatorExpression);
					if (val4 == null && expression != null && 0 <= s_IndexDigitalObservation)
					{
						IObservationType obj = s_possibleObservationTypes[s_IndexDigitalObservation];
						val4 = (IExpressionObservation)(object)((obj is IExpressionObservation) ? obj : null);
						stDetail = ((!bOperatorExpression) ? (stDetail + " = TRUE") : $"({stDetail}) = TRUE");
					}
					if (val4 != null)
					{
						IObservationType observationType3 = alarm.ObservationType;
						IObservationType observationType4 = _node.Alarm.ObservationType;
						SwitchObservationType(alarm, ((IObservationType)val4).NewInstance, ((IObservationType)val4).NewInstance);
						EditorPosition result = ApplyDetails(stDetail, bWithinRecursiveCall: true, out bInvalidExpression);
						if (bInvalidExpression)
						{
							SwitchObservationType(alarm, observationType3, observationType4);
						}
						return result;
					}
				}
				if (val4 == null)
				{
					bInvalidExpression = true;
					APEnvironment.MessageService.Error(Strings.InvalidExpression_Error, string.Empty, (object[])null);
				}
			}
		}
		return base.EditorPosition;
	}

	private void SwitchObservationType(IAlarm alarm, IObservationType observationTypeAlarm, IObservationType observationTypeNode)
	{
		alarm.ObservationType = observationTypeAlarm.NewInstance;
		_node.Alarm.ObservationType = observationTypeNode.NewInstance;
		_alarmGroupObjectModel.AlarmTreeTableModel.RaiseChanged(_node);
		ChangeAlarmObservationTypeTreeTableNodeAction.HandleObservationTypeChanged(_node.Alarm.ObservationType, _alarmGroupObjectEditorModelListener);
	}

	private IExpressionObservation FindSuitableInstance(string stExpression, out IExpression expression, out bool bOperatorExpression)
	{
		//IL_005c: Unknown result type (might be due to invalid IL or missing references)
		IExpressionObservation result = null;
		bOperatorExpression = false;
		IScanner val = ((ILanguageModelManager)APEnvironment.LanguageModelMgr).CreateScanner(stExpression, false, false, false, false);
		IParser obj = ((ILanguageModelManager)APEnvironment.LanguageModelMgr).CreateParser(val);
		IParser2 val2 = (IParser2)(object)((obj is IParser2) ? obj : null);
		expression = val2.ParseExpression();
		bool flag = false;
		int num = 0;
		IExpression obj2 = expression;
		IOperatorExpression val3 = (IOperatorExpression)(object)((obj2 is IOperatorExpression) ? obj2 : null);
		if (val3 != null)
		{
			bOperatorExpression = true;
			while (!flag && num < s_possibleObservationTypes.Length)
			{
				IObservationType obj3 = s_possibleObservationTypes[num];
				IExpressionObservation2 val4 = (IExpressionObservation2)(object)((obj3 is IExpressionObservation2) ? obj3 : null);
				if (val4 != null)
				{
					try
					{
						val4.CheckSupportedOperator(val3.Code);
						flag = !(val4 is IChangeObservation);
					}
					catch (ArgumentException)
					{
					}
				}
				if (flag)
				{
					result = (IExpressionObservation)(object)val4;
				}
				else
				{
					num++;
				}
			}
		}
		return result;
	}
}
