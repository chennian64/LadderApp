using System.Collections.Generic;
using System.Drawing;
using _3S.CoDeSys.AlarmConfigurationEditors.Compare.AssignmentDescription;
using _3S.CoDeSys.AlarmConfigurationObjects;
using _3S.CoDeSys.Core.LanguageModel;
using _3S.CoDeSys.Core.Objects;
using _3S.CoDeSys.ProjectCompare;
using _3S.CoDeSys.RuntimeStorage;
using _3S.CoDeSys.TextList;

namespace _3S.CoDeSys.AlarmConfigurationEditors.Compare.Nodes;

internal class EditableDiffNode : AttributedDiffNode, IDiffGenericNode, IDiffGenericNodeWithSimpleValue
{
	protected readonly object _value;

	protected readonly ConfigurationEntry _eConfigurationEntry;

	private readonly IAssignmentDescription _assignmentDescription;

	protected Icon _icon;

	public IList<IDiffGenericNode> ChildNodes => (IList<IDiffGenericNode>)(object)new IDiffGenericNode[0];

	public virtual Icon Icon => _icon;

	public object Value => _value;

	internal EditableDiffNode(object value, ConfigurationEntry eConfigurationEntry, IAssignmentDescription assignmentDescription)
	{
		_value = value;
		_eConfigurationEntry = eConfigurationEntry;
		_assignmentDescription = assignmentDescription;
	}

	internal EditableDiffNode(object value, ConfigurationEntry eConfigurationEntry, IAssignmentDescription assignmentDescription, Icon icon)
	{
		_value = value;
		_eConfigurationEntry = eConfigurationEntry;
		_assignmentDescription = assignmentDescription;
		_icon = icon;
	}

	internal EditableDiffNode(object value, ConfigurationEntry eConfigurationEntry)
	{
		_value = value;
		_eConfigurationEntry = eConfigurationEntry;
	}

	internal EditableDiffNode(object value, ConfigurationEntry eConfigurationEntry, Icon icon)
	{
		_value = value;
		_eConfigurationEntry = eConfigurationEntry;
		_icon = icon;
	}

	public virtual bool EqualsFlat(IDiffGenericNode other)
	{
		if (!(other is EditableDiffNode editableDiffNode))
		{
			return false;
		}
		if (_value == null)
		{
			return editableDiffNode._value == null;
		}
		return _value.Equals(editableDiffNode._value);
	}

	public virtual string GetString()
	{
		if (_value == null)
		{
			return string.Empty;
		}
		return _value.ToString();
	}

	public virtual void AssignValue(IObject modifiableObject, object value)
	{
		//IL_000a: Unknown result type (might be due to invalid IL or missing references)
		//IL_0015: Expected O, but got Unknown
		//IL_0020: Unknown result type (might be due to invalid IL or missing references)
		//IL_002b: Expected O, but got Unknown
		//IL_0036: Unknown result type (might be due to invalid IL or missing references)
		//IL_0041: Expected O, but got Unknown
		if (modifiableObject is IAlarmGroupObject3)
		{
			AssignValue((IAlarmGroupObject3)modifiableObject, value);
		}
		else if (modifiableObject is IAlarmClassObject)
		{
			AssignValue((IAlarmClassObject)modifiableObject, value);
		}
		else if (modifiableObject is IDatabaseFileAlarmStorageObject)
		{
			AssignValue((IDatabaseFileAlarmStorageObject)modifiableObject, value);
		}
	}

	private void AssignValue(IAlarmGroupObject3 alarmGroupObject, object value)
	{
		//IL_0235: Unknown result type (might be due to invalid IL or missing references)
		//IL_023f: Expected O, but got Unknown
		//IL_0228: Unknown result type (might be due to invalid IL or missing references)
		//IL_0232: Expected O, but got Unknown
		//IL_00c9: Unknown result type (might be due to invalid IL or missing references)
		//IL_00d3: Expected O, but got Unknown
		//IL_00ff: Unknown result type (might be due to invalid IL or missing references)
		//IL_0106: Expected O, but got Unknown
		//IL_0122: Unknown result type (might be due to invalid IL or missing references)
		//IL_0139: Unknown result type (might be due to invalid IL or missing references)
		//IL_013f: Unknown result type (might be due to invalid IL or missing references)
		//IL_0150: Unknown result type (might be due to invalid IL or missing references)
		//IL_0167: Unknown result type (might be due to invalid IL or missing references)
		//IL_01ac: Unknown result type (might be due to invalid IL or missing references)
		//IL_01b2: Unknown result type (might be due to invalid IL or missing references)
		//IL_017e: Unknown result type (might be due to invalid IL or missing references)
		//IL_01c3: Unknown result type (might be due to invalid IL or missing references)
		//IL_01c9: Unknown result type (might be due to invalid IL or missing references)
		//IL_0195: Unknown result type (might be due to invalid IL or missing references)
		if (_assignmentDescription is IAlarmAssignmentDescription)
		{
			int iWhichLatchVariable = -1;
			IAlarmAssignmentDescription alarmAssignmentDescription = (IAlarmAssignmentDescription)_assignmentDescription;
			IAlarm val = ((IAlarmGroupObject)alarmGroupObject).Alarms[alarmAssignmentDescription.Index];
			switch (_eConfigurationEntry)
			{
			case ConfigurationEntry.AlarmID:
				val.ID = (string)value;
				break;
			case ConfigurationEntry.AlarmDeactivation:
				val.Deactivation = (string)value;
				break;
			case ConfigurationEntry.AlarmAlarmClass:
				val.SetAlarmClass((IAlarmClassObject)value);
				break;
			case ConfigurationEntry.MinPendingTime:
				val.MinPendingTime = (string)value;
				break;
			case ConfigurationEntry.LatchVar1:
				val.LatchVariable1 = (string)value;
				break;
			case ConfigurationEntry.LatchVar2:
				val.LatchVariable2 = (string)value;
				break;
			case ConfigurationEntry.HigherPrioAlarm:
			{
				string higherPrioAlarm = null;
				IAlarm val3 = (IAlarm)value;
				if (val3 != null)
				{
					higherPrioAlarm = val3.ID;
				}
				val.HigherPrioAlarm = higherPrioAlarm;
				break;
			}
			case ConfigurationEntry.DigitalExpression:
			case ConfigurationEntry.UpperLimitExpression:
			case ConfigurationEntry.LowerLimitExpression:
			case ConfigurationEntry.AreaExpression:
			case ConfigurationEntry.ChangeExpression:
				((IExpressionObservation)val.ObservationType).Expression = (string)value;
				break;
			case ConfigurationEntry.DigitalComparison:
			case ConfigurationEntry.UpperLimitComparison:
			case ConfigurationEntry.LowerLimitComparison:
				((ISingleComparisonObservation)val.ObservationType).Comparison = (Operator)value;
				break;
			case ConfigurationEntry.DigitalExpressionToCompareWith:
			case ConfigurationEntry.UpperLimitExpressionToCompareWith:
			case ConfigurationEntry.LowerLimitExpressionToCompareWith:
				((ISingleComparisonObservation)val.ObservationType).ExpressionToCompare = (string)value;
				break;
			case ConfigurationEntry.UpperLimitHysteresis:
			case ConfigurationEntry.LowerLimitHysteresis:
			case ConfigurationEntry.AreaHysteresis:
				((IHysteresisSupportingObservation)val.ObservationType).Hysteresis = (string)value;
				break;
			case ConfigurationEntry.AreaLowerBoundExpression:
				((IAreaObservation)val.ObservationType).LowerBound = (string)value;
				break;
			case ConfigurationEntry.AreaUpperBoundExpression:
				((IAreaObservation)val.ObservationType).UpperBound = (string)value;
				break;
			case ConfigurationEntry.AreaLowerBoundOperator:
				((IAreaObservation)val.ObservationType).ComparisonLowerBound = (Operator)value;
				break;
			case ConfigurationEntry.AreaUpperBoundOperator:
				((IAreaObservation)val.ObservationType).ComparisonUpperBound = (Operator)value;
				break;
			default:
			{
				IAlarm3 val2 = (IAlarm3)(object)((val is IAlarm3) ? val : null);
				if (val2 != null && IsLatchVariable(_eConfigurationEntry, out iWhichLatchVariable) && iWhichLatchVariable <= val2.CountLatchVariables)
				{
					val2.SetLatchVariable(iWhichLatchVariable, (string)value);
				}
				break;
			}
			}
		}
		else
		{
			switch (_eConfigurationEntry)
			{
			case ConfigurationEntry.TextList:
				((IAlarmGroupObject2)alarmGroupObject).SetTextList((ITextListObject)value);
				break;
			case ConfigurationEntry.AlarmGroupAlarmStorage:
				((IAlarmGroupObject)alarmGroupObject).SetAlarmStorage((IAlarmStorageObject)value);
				break;
			case ConfigurationEntry.AlarmGroupDeactivation:
				((IAlarmGroupObject)alarmGroupObject).Deactivation = (string)value;
				break;
			}
		}
	}

	private void AssignValue(IAlarmClassObject alarmClassObject, object value)
	{
		//IL_002c: Unknown result type (might be due to invalid IL or missing references)
		//IL_0031: Unknown result type (might be due to invalid IL or missing references)
		//IL_00ce: Unknown result type (might be due to invalid IL or missing references)
		//IL_01d7: Unknown result type (might be due to invalid IL or missing references)
		//IL_0059: Unknown result type (might be due to invalid IL or missing references)
		//IL_0041: Unknown result type (might be due to invalid IL or missing references)
		//IL_01a7: Unknown result type (might be due to invalid IL or missing references)
		//IL_015c: Unknown result type (might be due to invalid IL or missing references)
		//IL_0175: Unknown result type (might be due to invalid IL or missing references)
		//IL_018e: Unknown result type (might be due to invalid IL or missing references)
		//IL_00a7: Unknown result type (might be due to invalid IL or missing references)
		//IL_02c4: Unknown result type (might be due to invalid IL or missing references)
		//IL_0235: Unknown result type (might be due to invalid IL or missing references)
		//IL_0251: Unknown result type (might be due to invalid IL or missing references)
		//IL_025b: Expected O, but got Unknown
		//IL_027b: Unknown result type (might be due to invalid IL or missing references)
		//IL_0285: Expected O, but got Unknown
		if (_assignmentDescription is IAlarmStateTransitionAssignmentDescription)
		{
			IAlarmStateTransitionAssignmentDescription alarmStateTransitionAssignmentDescription = (IAlarmStateTransitionAssignmentDescription)_assignmentDescription;
			if (ConfigurationEntry.RelevantTransition == _eConfigurationEntry)
			{
				bool num = (bool)value;
				AlarmStateTransition stateTransition = alarmStateTransitionAssignmentDescription.StateTransition;
				if (num)
				{
					alarmClassObject.NotificationActions[alarmStateTransitionAssignmentDescription.Index].AddRelevantTransition(stateTransition);
				}
				else
				{
					alarmClassObject.NotificationActions[alarmStateTransitionAssignmentDescription.Index].RemoveRelevantTransition(stateTransition);
				}
			}
		}
		else if (_assignmentDescription is IParameterAssignmentDescription)
		{
			IParameterAssignmentDescription parameterAssignmentDescription = (IParameterAssignmentDescription)_assignmentDescription;
			IAlarmNotificationAction val = alarmClassObject.NotificationActions[parameterAssignmentDescription.Index];
			switch (_eConfigurationEntry)
			{
			case ConfigurationEntry.CallNotifiableAdditionalParameterAssigment:
				((ICallNotifiable)val.Executable).StructureComponents[parameterAssignmentDescription.ParameterIndex].RValue = (string)value;
				break;
			case ConfigurationEntry.ExecuteNotifiableParameters:
				((IExecuteNotifiable)val.Executable).Parameters[parameterAssignmentDescription.ParameterIndex] = (string)value;
				break;
			}
		}
		else if (_assignmentDescription is INotificationActionAssignmentDescription)
		{
			INotificationActionAssignmentDescription notificationActionAssignmentDescription = (INotificationActionAssignmentDescription)_assignmentDescription;
			IAlarmNotificationAction val2 = alarmClassObject.NotificationActions[notificationActionAssignmentDescription.Index];
			switch (_eConfigurationEntry)
			{
			case ConfigurationEntry.NotificationActionDeactivation:
				val2.Deactivation = (string)value;
				break;
			case ConfigurationEntry.VariableNotifiableLValue:
				((IVariableNotifiable)val2.Executable).LValue = (string)value;
				break;
			case ConfigurationEntry.VariableNotifiableRValue:
				((IVariableNotifiable)val2.Executable).RValue = (string)value;
				break;
			case ConfigurationEntry.CallNotifiableFBInstance:
				((ICallNotifiable)val2.Executable).FunctionblockInstance = (string)value;
				break;
			case ConfigurationEntry.ExecuteNotifiableExecutable:
				((IExecuteNotifiable)val2.Executable).Executable = (string)value;
				break;
			}
		}
		if (_assignmentDescription is IAlarmStateAssignmentDescription)
		{
			IAlarmStateAssignmentDescription alarmStateAssignmentDescription = (IAlarmStateAssignmentDescription)_assignmentDescription;
			IDisplayOptions displayOptions = alarmClassObject.GetDisplayOptions(alarmStateAssignmentDescription.State);
			switch (_eConfigurationEntry)
			{
			case ConfigurationEntry.FontName:
				displayOptions.FontName = (string)value;
				break;
			case ConfigurationEntry.FontSize:
				displayOptions.FontSize = (float)value;
				break;
			case ConfigurationEntry.FontStyle:
				displayOptions.Style = (FontStyleFlags)value;
				break;
			case ConfigurationEntry.FontColor:
				displayOptions.FontColor = (Color)value;
				break;
			case ConfigurationEntry.BackgroundColor:
				displayOptions.BackgroundColor = (INullableColor)value;
				break;
			case ConfigurationEntry.BitmapID:
				displayOptions.BitmapID = (string)value;
				break;
			case ConfigurationEntry.Transparent:
				displayOptions.Transparent = (bool)value;
				break;
			case ConfigurationEntry.TransparentColor:
				displayOptions.TransparentColor = (INullableColor)value;
				break;
			}
		}
		else
		{
			switch (_eConfigurationEntry)
			{
			case ConfigurationEntry.AlarmClassPriority:
				alarmClassObject.Priority = (byte)value;
				break;
			case ConfigurationEntry.AlarmClassArchiving:
				alarmClassObject.Archiving = (bool)value;
				break;
			case ConfigurationEntry.AlarmClassAcknowledgeMethod:
				alarmClassObject.AcknowledgeMethod = (AcknowledgeMethod)value;
				break;
			case ConfigurationEntry.AlarmClassAcknowledgeSeparately:
				alarmClassObject.AcknowledgeSeparately = (bool)value;
				break;
			}
		}
	}

	private void AssignValue(IDatabaseFileAlarmStorageObject alarmStorageObject, object value)
	{
		if (ConfigurationEntry.Subdirectory == _eConfigurationEntry)
		{
			((IDatabaseFileRuntimeStorage)alarmStorageObject).SubDirectory = (string)value;
		}
	}

	private bool IsLatchVariable(ConfigurationEntry eConfigurationEntry, out int iWhichLatchVariable)
	{
		bool result = false;
		iWhichLatchVariable = -1;
		int num = 1000;
		int num2 = 1999;
		if (num <= (int)eConfigurationEntry && (int)eConfigurationEntry <= num2)
		{
			result = true;
			iWhichLatchVariable = (int)(eConfigurationEntry - num);
		}
		return result;
	}
}
