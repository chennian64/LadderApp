using System.Text;

namespace _3S.CoDeSys.AlarmConfigurationObjects.CodeGeneration.NotificationActions;

internal sealed class VariableNotifableSTCodeGenerator : AbstractNotifableSTCodeGenerator
{
	private VariableNotifiable _variableNotifiable;

	protected override string MethodExecuteImplementationAction
	{
		get
		{
			string errorPositionPragma = GetErrorPositionPragma((AlarmNotificationActionProperty)2, (EditorPosition)8);
			string errorPositionPragma2 = GetErrorPositionPragma((AlarmNotificationActionProperty)2, (EditorPosition)9);
			StringBuilder stringBuilder = new StringBuilder();
			if (string.IsNullOrEmpty(_variableNotifiable.LValue))
			{
				stringBuilder.Append($"{_stMessageGuidPragma}\t{errorPositionPragma}\r\n{Utils.GetPrecompileErrorPragma(Strings.IncompleteConfiguration_Error)}\r\n");
			}
			if (string.IsNullOrEmpty(_variableNotifiable.RValue))
			{
				stringBuilder.Append($"{_stMessageGuidPragma}\t{errorPositionPragma2}\r\n{Utils.GetPrecompileErrorPragma(Strings.IncompleteConfiguration_Error)}\r\n");
			}
			if (stringBuilder.Length == 0)
			{
				if (CompilerVersions.GE_V35)
				{
					stringBuilder.Append($"IF FALSE THEN\r\n\t\t\t\t\ttempVar1 := {errorPositionPragma}{_variableNotifiable.LValue};\r\n\t\t\t\tEND_IF");
				}
				string rValue = _variableNotifiable.RValue;
				string text = rValue;
				text = APEnvironment.TokenBasedReplacer.ReplaceTokenInString(text, "STATE", "itfAlarm.GetState()");
				string text2 = string.Format("(itfAlarm.GetState() = {0}AlarmState.Active)", "AlarmManager.");
				text = APEnvironment.TokenBasedReplacer.ReplaceTokenInString(text, "ALARM", text2);
				string text3 = string.Format("{0}ReplaceAlarmPlaceholders2(cbsRValue, cbsLValue, itfAlarm);", "AlarmManager.");
				if (CompilerVersions.GE_V35_3_40)
				{
					text3 = string.Format("{{IF defined(variable:AlarmVersionConstants._ALARMMANAGER_VERSION_LARGEROREQUAL_3_5_3_40_)}}\r\n                                {0}ReplaceAlarmPlaceholders2Fallback(cbsRValue, cbsLValue, itfAlarm);\r\n                            {{ELSE}}\r\n                                {0}ReplaceAlarmPlaceholders2(cbsRValue, cbsLValue, itfAlarm);\r\n                            {{END_IF}}", "AlarmManager.");
				}
				if (CompilerVersions.GE_V35_6)
				{
					stringBuilder.Append(string.Format("{0}\t\r\n\t\t\t\t    {{IF hastype(variable:{2}, STRING) OR hastype(variable:{2}, WSTRING)}}\r\n\t\t\t\t\t    {0}\t\r\n\t\t\t\t\t    tempVar1 := {3}{4};\r\n\t\t\t\t\t    cbsRValue.Initialize(ADR(tempVar1), __TYPEOF(tempVar1));\r\n\t\t\t\t\t    {0}\t\r\n\t\t\t\t\t    cbsLValue.Init(ADR({1}{2}), SIZEOF({1}{2}), __TYPEOF({1}{2}));\r\n\t\t\t\t\t    {6}\r\n\t\t\t\t    {{ELSE}}\r\n\t\t\t\t        {0}\t{1}{2} :=\r\n\t\t\t\t        {0}\t{3}{5};\r\n\t\t\t\t    {{END_IF}}", _stMessageGuidPragma, errorPositionPragma, _variableNotifiable.LValue, errorPositionPragma2, rValue, text, text3));
				}
				else
				{
					stringBuilder.Append(string.Format("{0}\t\r\n\t\t\t\t    IF __TYPEOF({1}{2}) = __SYSTEM.TYPE_CLASS.TYPE_STRING OR __TYPEOF({1}{2}) = __SYSTEM.TYPE_CLASS.TYPE_WSTRING THEN\r\n\t\t\t\t\t    {0}\t\r\n\t\t\t\t\t    tempVar1 := {3}{4};\r\n\t\t\t\t\t    cbsRValue.Initialize(ADR(tempVar1), __TYPEOF(tempVar1));\r\n\t\t\t\t\t    {0}\t\r\n\t\t\t\t\t    cbsLValue.Init(ADR({1}{2}), SIZEOF({1}{2}), __TYPEOF({1}{2}));\r\n\t\t\t\t\t    {6}\r\n\t\t\t\t    ELSE\r\n\t\t\t\t    {0}\t{1}{2} :=\r\n\t\t\t\t    {0}\t{3}{5};\r\n\t\t\t\t    END_IF", _stMessageGuidPragma, errorPositionPragma, _variableNotifiable.LValue, errorPositionPragma2, rValue, text, text3));
				}
			}
			return stringBuilder.ToString();
		}
	}

	protected override string NotifiableType => "VariableNotifiable";

	protected override string MethodExecuteAttributes
	{
		get
		{
			if (CompilerVersions.GE_V35_9)
			{
				return "{warning disable C0394}";
			}
			return string.Empty;
		}
	}

	protected override string MethodExecuteLocalVariables => string.Format("\r\n\tcbsLValue : {0}CharBufferString(0, __SYSTEM.TYPE_CLASS.TYPE_NONE);\r\n\tcbsRValue : {0}CharBufferString(0, __SYSTEM.TYPE_CLASS.TYPE_NONE); \r\n\ttempVar1 : __LAZY;", "AlarmManager.Stu.");

	internal VariableNotifableSTCodeGenerator(VariableNotifiable variableNotifiable, IAlarmNotificationAction alarmNotificationAction, int iIndex, string stMessageGuidPragma, string stUniqueID, string stAlarmClassName)
		: base(alarmNotificationAction, variableNotifiable, iIndex, stMessageGuidPragma, stUniqueID, stAlarmClassName)
	{
		_variableNotifiable = variableNotifiable;
	}
}
