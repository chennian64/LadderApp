using System.Text;

namespace _3S.CoDeSys.AlarmConfigurationObjects.CodeGeneration.NotificationActions;

internal sealed class CallNotifableSTCodeGenerator : AbstractNotifableSTCodeGenerator
{
	private CallNotifiable _callNotifiable;

	protected override string MethodExecuteImplementationAction
	{
		get
		{
			StringBuilder stringBuilder = new StringBuilder();
			stringBuilder.AppendLine("{implicit on}");
			string text = null;
			string text2 = null;
			if (string.IsNullOrEmpty(_callNotifiable.FunctionblockInstance))
			{
				text2 = ((!CompilerVersions.GE_V35_3) ? Utils.GetPrecompileErrorPragma(Strings.IncompleteConfiguration_Error) : Utils.GetCompileErrorPragma(Strings.IncompleteConfiguration_Error));
			}
			else
			{
				string text3 = null;
				if (string.IsNullOrEmpty(_callNotifiable.AdditionalParameterStructure))
				{
					text3 = string.Format("{0}AlarmConstants.NULL", "AlarmManager.");
				}
				else
				{
					text3 = "ADR(additionalParameters)";
					if (_callNotifiable.StructureComponents != null && _callNotifiable.StructureComponents.Length != 0)
					{
						for (int i = 0; i < _callNotifiable.StructureComponents.Length; i++)
						{
							text = GetErrorPositionPragma(i);
							text2 = null;
							if (string.IsNullOrEmpty(_callNotifiable.StructureComponents[i].RValue))
							{
								if (_callNotifiable.StructureComponents[i].Mandatory)
								{
									text2 = Utils.GetPrecompileErrorPragma(Strings.MandatoryComponentEmpty_Error);
								}
							}
							else
							{
								text2 = $"additionalParameters.{_callNotifiable.StructureComponents[i].LValue} := {text}{_callNotifiable.StructureComponents[i].RValue};";
							}
							if (text2 != null)
							{
								stringBuilder.AppendFormat("{0}\t{1}\r\n{2}\r\n", _stMessageGuidPragma, text, text2);
							}
						}
					}
				}
				text2 = $"{_callNotifiable.FunctionblockInstance}.Execute(eCurrTransition, itfAlarm, {text3});";
			}
			text = GetErrorPositionPragma((AlarmNotificationActionProperty)2, (EditorPosition)10);
			stringBuilder.AppendFormat("{0}\t{1}{2}\r\n\r\n", _stMessageGuidPragma, text, text2);
			stringBuilder.AppendLine("{implicit off}");
			return stringBuilder.ToString();
		}
	}

	protected override string NotifiableType => "CallNotifiable";

	protected override string FunctionBlockLocalVariables
	{
		get
		{
			if (!string.IsNullOrEmpty(_callNotifiable.AdditionalParameterStructure))
			{
				string errorPositionPragma = GetErrorPositionPragma((AlarmNotificationActionProperty)2, (EditorPosition)10);
				return $"{_stMessageGuidPragma}\t{errorPositionPragma}\r\nadditionalParameters : {_callNotifiable.AdditionalParameterStructure};\r\n";
			}
			return string.Empty;
		}
	}

	internal CallNotifableSTCodeGenerator(CallNotifiable callNotifiable, IAlarmNotificationAction alarmNotificationAction, int iIndex, string stMessageGuidPragma, string stUniqueID, string stAlarmClassName)
		: base(alarmNotificationAction, callNotifiable, iIndex, stMessageGuidPragma, stUniqueID, stAlarmClassName)
	{
		_callNotifiable = callNotifiable;
	}

	private string GetErrorPositionPragma(int iIndexStructureComponentAssignment)
	{
		//IL_0027: Unknown result type (might be due to invalid IL or missing references)
		//IL_002c: Unknown result type (might be due to invalid IL or missing references)
		//IL_0034: Unknown result type (might be due to invalid IL or missing references)
		//IL_0035: Unknown result type (might be due to invalid IL or missing references)
		Utils.EditorPositionCalculator.CombineRows(_iIndex, iIndexStructureComponentAssignment);
		int columnIndex = APEnvironment.AdditionalParameterStructureTableColumns.GetColumnIndex((AdditionalParameterStructureProperty)2);
		EditorPosition val = ((IEditorPositionCalculator)Utils.EditorPositionCalculator).CalculateEditorPosition((EmbeddedSubelement)4, iIndexStructureComponentAssignment, (byte)columnIndex);
		return Utils.GetErrorPositionPragma((EditorPosition)(_iIndex | val));
	}
}
