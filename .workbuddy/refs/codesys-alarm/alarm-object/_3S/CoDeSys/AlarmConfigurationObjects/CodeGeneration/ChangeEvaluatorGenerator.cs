using System.Collections.Generic;
using System.IO;
using System.Text;
using System.Xml;

namespace _3S.CoDeSys.AlarmConfigurationObjects.CodeGeneration;

internal sealed class ChangeEvaluatorGenerator : OriginalDataSourceTypeGenerator
{
	private const string METHOD_HAS_CHANGED = "HasChanged";

	private static readonly string[] SUPPORTED_TYPES = new string[19]
	{
		"LREAL", "REAL", "LINT", "DINT", "INT", "SINT", "ULINT", "UDINT", "UINT", "USINT",
		"TIME", "LWORD", "DWORD", "WORD", "BYTE", "BOOL", "DATE_AND_TIME", "DATE", "TIME_OF_DAY"
	};

	private string _stTypeCheckPragma;

	private AlarmGroupObject _alarmGroupObject;

	private AlarmEnumGenerator _alarmEnumGenerator;

	private string _stMethodHasChangedImplementation;

	internal bool ContainsCode => !string.IsNullOrEmpty(MethodHasChangedImplementation);

	internal string ChangeEvaluatorFbName => string.Format("{0}{1}_ChangeEvaluator", "__Alm_", _alarmGroupObject.MetaObject.Name);

	private string ChangeEvaluatorFbDeclaration
	{
		get
		{
			//IL_0044: Unknown result type (might be due to invalid IL or missing references)
			//IL_0049: Invalid comparison between I4 and Unknown
			string empty = string.Empty;
			string empty2 = string.Empty;
			StringBuilder stringBuilder = new StringBuilder();
			StringBuilder stringBuilder2 = new StringBuilder();
			IAlarm[] alarms = _alarmGroupObject.Alarms;
			int num = 0;
			if (alarms != null)
			{
				for (int i = 0; i < alarms.Length; i++)
				{
					IObservationType observationType = alarms[i].ObservationType;
					if (observationType != null && 5 == (int)observationType.Type)
					{
						num++;
						stringBuilder.AppendFormat("\tbInitialized{0} : BOOL;\n", num);
						stringBuilder2.AppendFormat("\tprevVal{0} : __LAZY;\n", num);
					}
				}
			}
			empty = stringBuilder.ToString();
			empty2 = stringBuilder2.ToString();
			return string.Format("{{implicit on}}\r\n{0}\r\n{1}FUNCTION_BLOCK {2} IMPLEMENTS {3}IChangeEvaluator\r\n{{implicit off}}\r\nVAR_STAT\r\n\t{4}\r\n\t{5}\r\nEND_VAR\r\n", base.OriginalDataSourceTypeAttribute, _alarmGroupObject.MessageGuidPragma, ChangeEvaluatorFbName, "AlarmManager.", empty, empty2);
		}
	}

	private string ChangeEvaluatorFbImplementation
	{
		get
		{
			//IL_0037: Unknown result type (might be due to invalid IL or missing references)
			//IL_003c: Invalid comparison between I4 and Unknown
			string empty = string.Empty;
			StringBuilder stringBuilder = new StringBuilder();
			IAlarm[] alarms = _alarmGroupObject.Alarms;
			int num = 0;
			if (alarms != null)
			{
				for (int i = 0; i < alarms.Length; i++)
				{
					IObservationType observationType = alarms[i].ObservationType;
					if (observationType != null && 5 == (int)observationType.Type)
					{
						num++;
						string errorPositionPragma = GetErrorPositionPragma(alarms[i]);
						try
						{
							stringBuilder.AppendFormat("{0}\r\nprevVal{2} := {1}{3};\r\n", _alarmGroupObject.MessageGuidPragma, errorPositionPragma, num, ((IConfigurable)observationType).Details);
						}
						catch (IncompleteConfigurationException)
						{
							stringBuilder.Append(Utils.GetPrecompileErrorPragma(Strings.IncompleteAlarmConfiguration_Error));
						}
					}
				}
			}
			empty = stringBuilder.ToString();
			return $"{_alarmGroupObject.MessageGuidPragma}{empty}\n";
		}
	}

	private string MethodHasChangedDeclaration => string.Format("{0}METHOD {1} : BOOL\r\nVAR_INPUT\r\n\tuiID\t: {2}{3};\r\nEND_VAR\r\n", _alarmGroupObject.MessageGuidPragma, "HasChanged", "AlarmManager.", "ALARM_ID");

	private string MethodHasChangedImplementation
	{
		get
		{
			//IL_0156: Expected O, but got Unknown
			//IL_016a: Unknown result type (might be due to invalid IL or missing references)
			//IL_0173: Unknown result type (might be due to invalid IL or missing references)
			//IL_017a: Expected I8, but got Unknown
			//IL_005a: Unknown result type (might be due to invalid IL or missing references)
			//IL_005f: Invalid comparison between I4 and Unknown
			if (_stMethodHasChangedImplementation == null)
			{
				StringBuilder stringBuilder = new StringBuilder();
				IAlarm[] alarms = _alarmGroupObject.Alarms;
				if (alarms != null)
				{
					string enumName = _alarmEnumGenerator.EnumName;
					stringBuilder.AppendLine("CASE uiID OF");
					int num = 0;
					for (int i = 0; i < alarms.Length; i++)
					{
						IObservationType observationType = alarms[i].ObservationType;
						if (observationType == null || 5 != (int)observationType.Type)
						{
							continue;
						}
						stringBuilder.AppendLine(Utils.GetErrorPositionPragma(alarms[i], (AlarmProperty)1));
						stringBuilder.AppendLine($"{enumName}.{_alarmEnumGenerator.GetEnumMemberName(alarms[i].ID)} : ");
						string errorPositionPragma = GetErrorPositionPragma(alarms[i]);
						string text = string.Empty;
						if (CompilerVersions.GE_V35_11 && _alarmGroupObject.IsAlarmStorageConfigured())
						{
							StringBuilder stringBuilder2 = new StringBuilder();
							stringBuilder2.AppendLine(string.Format(_stTypeCheckPragma, ((IConfigurable)observationType).Details));
							stringBuilder2.AppendLine(Utils.GetCompileWarningPragma(string.Format(Strings.InvalidChangeVarType_Error, ((IConfigurable)observationType).Details)));
							stringBuilder2.AppendLine("{END_IF}");
							text = stringBuilder2.ToString();
						}
						try
						{
							num++;
							stringBuilder.AppendFormat("IF bInitialized{0} THEN\r\n\t\t{1}\r\n\t\tHasChanged := prevVal{0} <> {2}{3};\r\n\tELSE\r\n\t\tbInitialized{0} := TRUE;\r\n\tEND_IF\r\n\t{1}\r\n\tprevVal{0} := {2}{3};\r\n    {4}\r\n", num, _alarmGroupObject.MessageGuidPragma, errorPositionPragma, ((IConfigurable)observationType).Details, text);
						}
						catch (IncompleteConfigurationException val)
						{
							IncompleteConfigurationException val2 = val;
							stringBuilder.Append(_alarmGroupObject.MessageGuidPragma);
							if ((int)val2.EditorPosition != 0)
							{
								long num2 = (long)val2.EditorPosition;
								stringBuilder.Append(Utils.GetErrorPositionPragma((EditorPosition)num2));
							}
							stringBuilder.Append(Utils.GetPrecompileErrorPragma(Strings.IncompleteAlarmConfiguration_Error));
						}
					}
					stringBuilder.AppendLine("END_CASE;");
				}
				_stMethodHasChangedImplementation = stringBuilder.ToString();
			}
			return _stMethodHasChangedImplementation;
		}
	}

	internal ChangeEvaluatorGenerator(AlarmGroupObject alarmGroupObject, AlarmEnumGenerator alarmEnumGenerator)
	{
		_alarmGroupObject = alarmGroupObject;
		_alarmEnumGenerator = alarmEnumGenerator;
		if (!CompilerVersions.GE_V35_11)
		{
			return;
		}
		StringBuilder stringBuilder = new StringBuilder();
		stringBuilder.Append("{{IF NOT(");
		for (int i = 0; i < SUPPORTED_TYPES.Length; i++)
		{
			if (0 < i)
			{
				stringBuilder.Append(" OR ");
			}
			stringBuilder.Append("(hastype (variable: {0}, ").Append(SUPPORTED_TYPES[i]).Append("))");
		}
		stringBuilder.Append(")}}");
		_stTypeCheckPragma = stringBuilder.ToString();
	}

	private string GetErrorPositionPragma(IAlarm alarm)
	{
		//IL_001f: Unknown result type (might be due to invalid IL or missing references)
		//IL_0024: Unknown result type (might be due to invalid IL or missing references)
		//IL_0028: Unknown result type (might be due to invalid IL or missing references)
		//IL_0029: Unknown result type (might be due to invalid IL or missing references)
		EditorPositionCalculator editorPositionCalculator = new EditorPositionCalculator();
		int columnIndex = APEnvironment.AlarmTableColumns.GetColumnIndex((AlarmProperty)3);
		EditorPosition val = ((IEditorPositionCalculator)editorPositionCalculator).CalculateEditorPosition((EmbeddedSubelement)3, alarm.ID.GetHashCode(), (byte)columnIndex);
		return Utils.GetErrorPositionPragma((EditorPosition)(0x7D | val));
	}

	internal string GenerateCode(List<List<string>> codeTables)
	{
		if (string.IsNullOrEmpty(MethodHasChangedImplementation))
		{
			return string.Empty;
		}
		StringWriter stringWriter = null;
		XmlTextWriter xmlTextWriter = null;
		try
		{
			stringWriter = new StringWriter();
			xmlTextWriter = new XmlTextWriter(stringWriter);
			xmlTextWriter.WriteStartElement("pou");
			xmlTextWriter.WriteAttributeString("id", _alarmGroupObject.LanguageModelData.ChangeEvaluatorGuid.ToString());
			xmlTextWriter.WriteAttributeString("name", ChangeEvaluatorFbName);
			xmlTextWriter.WriteStartElement("interface");
			xmlTextWriter.WriteString(base.DataSourceHiddenItemAttribute);
			xmlTextWriter.WriteString(Utils.AttributeNoPrecompileChecks);
			xmlTextWriter.WriteRaw(ChangeEvaluatorFbDeclaration);
			xmlTextWriter.WriteEndElement();
			xmlTextWriter.WriteStartElement("body");
			xmlTextWriter.WriteRaw(ChangeEvaluatorFbImplementation);
			xmlTextWriter.WriteEndElement();
			xmlTextWriter.WriteEndElement();
			xmlTextWriter.WriteStartElement("method");
			xmlTextWriter.WriteAttributeString("id", _alarmGroupObject.LanguageModelData.MethodHasChangedGuid.ToString());
			xmlTextWriter.WriteAttributeString("pou-id", _alarmGroupObject.LanguageModelData.ChangeEvaluatorGuid.ToString());
			xmlTextWriter.WriteAttributeString("name", "HasChanged");
			xmlTextWriter.WriteStartElement("interface");
			xmlTextWriter.WriteRaw(MethodHasChangedDeclaration);
			xmlTextWriter.WriteEndElement();
			Utils.AddMethodImplementation(MethodHasChangedImplementation, xmlTextWriter, codeTables);
			xmlTextWriter.WriteEndElement();
		}
		finally
		{
			xmlTextWriter?.Close();
			stringWriter?.Close();
		}
		return stringWriter.ToString();
	}
}
