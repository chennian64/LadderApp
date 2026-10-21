using System.Text;

namespace _3S.CoDeSys.AlarmConfigurationObjects.CodeGeneration.NotificationActions;

internal sealed class ExecuteNotifableSTCodeGenerator : AbstractNotifableSTCodeGenerator
{
	private ExecuteNotifiable _executeNotifiable;

	protected override string MethodExecuteLocalVariables => string.Format("result : {0}SysTypes.RTS_IEC_RESULT;\r\nstCmd : STRING(255);", "AlarmManager.");

	protected override string MethodExecuteImplementationAction
	{
		get
		{
			string text = null;
			if (string.IsNullOrEmpty(_executeNotifiable.Executable))
			{
				text = ((!CompilerVersions.GE_V35_3) ? Utils.GetPrecompileErrorPragma(Strings.IncompleteConfiguration_Error) : Utils.GetCompileErrorPragma(Strings.IncompleteConfiguration_Error));
			}
			else
			{
				StringBuilder stringBuilder = new StringBuilder();
				stringBuilder.AppendLine("{IF defined(pou:AlarmManager.SysProcess.SysProcessExecuteCommand)}");
				stringBuilder.Append("stCmd := '");
				stringBuilder.Append(_executeNotifiable.Executable);
				if (_executeNotifiable.Parameters != null)
				{
					for (int i = 0; i < _executeNotifiable.Parameters.Length; i++)
					{
						stringBuilder.Append(" ").Append(_executeNotifiable.Parameters[i]);
					}
				}
				stringBuilder.AppendLine("';");
				stringBuilder.AppendLine("AlarmManager.SysProcess.SysProcessExecuteCommand(stCmd, ADR(result));");
				stringBuilder.AppendLine("{ELSE}");
				stringBuilder.AppendLine(Utils.GetCompileErrorPragma(Strings.ExecuteNotSupported_Error));
				stringBuilder.AppendLine("{END_IF}");
				text = stringBuilder.ToString();
			}
			string errorPositionPragma = GetErrorPositionPragma((AlarmNotificationActionProperty)2, (EditorPosition)6);
			return $"{_stMessageGuidPragma}\t{errorPositionPragma}\r\n{text}\r\n";
		}
	}

	protected override string NotifiableType => "ExecuteNotifiable";

	internal ExecuteNotifableSTCodeGenerator(ExecuteNotifiable executeNotifiable, IAlarmNotificationAction alarmNotificationAction, int iIndex, string stMessageGuidPragma, string stUniqueID, string stAlarmClassName)
		: base(alarmNotificationAction, executeNotifiable, iIndex, stMessageGuidPragma, stUniqueID, stAlarmClassName)
	{
		_executeNotifiable = executeNotifiable;
	}
}
