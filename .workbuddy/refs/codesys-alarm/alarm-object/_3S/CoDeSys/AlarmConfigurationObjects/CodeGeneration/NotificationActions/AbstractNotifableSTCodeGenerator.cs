using System.Collections.Generic;
using System.IO;
using System.Text;
using System.Xml;
using _3S.CoDeSys.Core.LanguageModel;

namespace _3S.CoDeSys.AlarmConfigurationObjects.CodeGeneration.NotificationActions;

internal abstract class AbstractNotifableSTCodeGenerator : IAlarmNotifableSTCodeGenerator
{
	private const string METHOD_EXECUTE = "Execute";

	private IAlarmNotificationAction _alarmNotificationAction;

	private AbstractNotifiable _abstractNotifiable;

	protected int _iIndex;

	protected string _stMessageGuidPragma;

	private string _stUniqueID;

	private string _stAlarmClassName;

	public string FbName => string.Format("{0}{1}_{2}_{3}", "__Alm_", _stAlarmClassName, NotifiableType, _stUniqueID);

	private string FbDeclaration => string.Format("{{implicit on}}\r\n{0}FUNCTION_BLOCK {1} IMPLEMENTS {2}IAlarmNotifiable\r\nVAR\r\n{3}\r\nEND_VAR\r\n{{implicit off}}\r\n", _stMessageGuidPragma, FbName, "AlarmManager.", FunctionBlockLocalVariables);

	private string FbImplementation => $"{_stMessageGuidPragma};\n";

	protected virtual string MethodExecuteAttributes => string.Empty;

	private string MethodExecuteDeclaration => string.Format("{0}{1}METHOD {2}\r\nVAR_INPUT\r\n\teCurrTransition: {3}AlarmStateTransition;\r\n\titfAlarm : {3}IAlarm;\r\n\tpbyAdditionalData : POINTER TO BYTE;\r\nEND_VAR\r\nVAR\r\n\t{4}\r\nEND_VAR\r\n", _stMessageGuidPragma, MethodExecuteAttributes, "Execute", "AlarmManager.", MethodExecuteLocalVariables);

	private string MethodExecuteImplementation
	{
		get
		{
			StringBuilder stringBuilder = new StringBuilder();
			string relevantTransitions = RelevantTransitions;
			if (!string.IsNullOrEmpty(relevantTransitions))
			{
				string text = string.Empty;
				string text2 = string.Empty;
				if (!string.IsNullOrEmpty(_alarmNotificationAction.Deactivation))
				{
					string errorPositionPragma = GetErrorPositionPragma((AlarmNotificationActionProperty)3, (EditorPosition)0);
					text = $"{_stMessageGuidPragma}\r\nIF NOT {errorPositionPragma}{_alarmNotificationAction.Deactivation} THEN";
					text2 = "END_IF";
				}
				stringBuilder.AppendFormat("{{implicit on}}\r\n{0}\r\nIF {1} THEN\r\n\t{2}\r\nEND_IF\r\n{3}\r\n{{implicit off}}\r\n", text, relevantTransitions, MethodExecuteImplementationAction, text2);
			}
			return stringBuilder.ToString();
		}
	}

	private string RelevantTransitions
	{
		get
		{
			string result = null;
			AlarmStateTransition[] transitions = _alarmNotificationAction.StateGraph.Transitions;
			if (transitions != null)
			{
				StringBuilder stringBuilder = new StringBuilder();
				for (int i = 0; i < transitions.Length; i++)
				{
					if (_alarmNotificationAction.IsRelevantTransition(transitions[i]))
					{
						if (0 < stringBuilder.Length)
						{
							stringBuilder.Append(" OR ");
						}
						stringBuilder.AppendFormat("eCurrTransition = {0}AlarmStateTransition.{1}", "AlarmManager.", transitions[i]);
					}
				}
				result = stringBuilder.ToString();
			}
			return result;
		}
	}

	protected abstract string NotifiableType { get; }

	protected abstract string MethodExecuteImplementationAction { get; }

	protected virtual string MethodExecuteLocalVariables => string.Empty;

	protected virtual string FunctionBlockLocalVariables => string.Empty;

	internal AbstractNotifableSTCodeGenerator(IAlarmNotificationAction alarmNotificationAction, AbstractNotifiable abstractNotifiable, int iIndex, string stMessageGuidPragma, string stUniqueID, string stAlarmClassName)
	{
		_alarmNotificationAction = alarmNotificationAction;
		_abstractNotifiable = abstractNotifiable;
		_iIndex = iIndex;
		_stMessageGuidPragma = stMessageGuidPragma;
		_stUniqueID = stUniqueID;
		_stAlarmClassName = stAlarmClassName;
	}

	public string GetInstanceName(int iIndex)
	{
		return $"gen_Notifiable{iIndex}";
	}

	public string GenerateCode(List<List<string>> codeTables)
	{
		StringWriter stringWriter = null;
		XmlTextWriter xmlTextWriter = null;
		try
		{
			stringWriter = new StringWriter();
			xmlTextWriter = new XmlTextWriter(stringWriter);
			xmlTextWriter.WriteStartElement("pou");
			xmlTextWriter.WriteAttributeString("id", _abstractNotifiable.LanguageModelData.FbInstanceGuid.ToString());
			xmlTextWriter.WriteAttributeString("name", FbName);
			xmlTextWriter.WriteStartElement("interface");
			xmlTextWriter.WriteRaw(FbDeclaration);
			xmlTextWriter.WriteEndElement();
			xmlTextWriter.WriteStartElement("body");
			xmlTextWriter.WriteRaw(FbImplementation);
			xmlTextWriter.WriteEndElement();
			xmlTextWriter.WriteEndElement();
			xmlTextWriter.WriteStartElement("method");
			xmlTextWriter.WriteAttributeString("id", _abstractNotifiable.LanguageModelData.MethodExecuteGuid.ToString());
			xmlTextWriter.WriteAttributeString("pou-id", _abstractNotifiable.LanguageModelData.FbInstanceGuid.ToString());
			xmlTextWriter.WriteAttributeString("name", "Execute");
			xmlTextWriter.WriteStartElement("interface");
			xmlTextWriter.WriteRaw(MethodExecuteDeclaration);
			xmlTextWriter.WriteEndElement();
			Utils.AddMethodImplementation(MethodExecuteImplementation, xmlTextWriter, codeTables);
			xmlTextWriter.WriteEndElement();
		}
		finally
		{
			xmlTextWriter?.Close();
			stringWriter?.Close();
		}
		return stringWriter.ToString();
	}

	protected string GetErrorPositionPragma(AlarmNotificationActionProperty column, EditorPosition position)
	{
		//IL_0021: Unknown result type (might be due to invalid IL or missing references)
		//IL_0036: Unknown result type (might be due to invalid IL or missing references)
		//IL_003b: Unknown result type (might be due to invalid IL or missing references)
		//IL_003c: Unknown result type (might be due to invalid IL or missing references)
		//IL_003d: Unknown result type (might be due to invalid IL or missing references)
		//IL_003e: Unknown result type (might be due to invalid IL or missing references)
		APEnvironment.AlarmNotificationTableColumns.Initialize(_alarmNotificationAction.StateGraph.Transitions.Length);
		int columnIndex = APEnvironment.AlarmNotificationTableColumns.GetColumnIndex(column);
		EditorPosition val = ((IEditorPositionCalculator)new EditorPositionCalculator()).CalculateEditorPosition((EmbeddedSubelement)1, _iIndex, (byte)columnIndex);
		return Utils.GetErrorPositionPragma((EditorPosition)(position | val));
	}

	protected string ReplacePlaceholders(string stMessageExpression)
	{
		//IL_0017: Unknown result type (might be due to invalid IL or missing references)
		//IL_001d: Unknown result type (might be due to invalid IL or missing references)
		//IL_0022: Unknown result type (might be due to invalid IL or missing references)
		//IL_002c: Unknown result type (might be due to invalid IL or missing references)
		//IL_002f: Invalid comparison between Unknown and I4
		//IL_0031: Unknown result type (might be due to invalid IL or missing references)
		//IL_0034: Invalid comparison between Unknown and I4
		//IL_005d: Unknown result type (might be due to invalid IL or missing references)
		//IL_005e: Invalid comparison between I4 and Unknown
		//IL_0036: Unknown result type (might be due to invalid IL or missing references)
		//IL_0039: Invalid comparison between Unknown and I4
		StringBuilder stringBuilder = new StringBuilder();
		IScanner val = ((ILanguageModelManager)APEnvironment.LanguageModelMgr).CreateScanner(stMessageExpression, false, false, false, true);
		TokenType val2 = (TokenType)0;
		do
		{
			IToken val3 = null;
			val2 = val.GetNext(ref val3);
			string tokenText = val.GetTokenText(val3);
			if ((int)val2 != 9 && (int)val2 != 17)
			{
				if ((int)val2 != 21)
				{
					stringBuilder.Append(tokenText);
				}
			}
			else
			{
				stringBuilder.AppendFormat("{0}ReplaceAlarmPlaceholders({1}, alarm)", "AlarmManager.", tokenText);
			}
		}
		while (21 != (int)val2);
		return stringBuilder.ToString();
	}
}
