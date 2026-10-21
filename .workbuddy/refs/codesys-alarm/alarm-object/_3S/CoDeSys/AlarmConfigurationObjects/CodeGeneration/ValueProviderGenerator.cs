using System.Collections.Generic;
using System.IO;
using System.Text;
using System.Xml;

namespace _3S.CoDeSys.AlarmConfigurationObjects.CodeGeneration;

internal sealed class ValueProviderGenerator : OriginalDataSourceTypeGenerator
{
	private const string METHOD_GET_VALUE = "GetValue";

	private static readonly string[] LATCHVAR_TYPES = new string[19]
	{
		"LREAL", "REAL", "LINT", "DINT", "INT", "SINT", "ULINT", "UDINT", "UINT", "USINT",
		"TIME", "LWORD", "DWORD", "WORD", "BYTE", "BOOL", "DATE_AND_TIME", "DATE", "TIME_OF_DAY"
	};

	private string _stLatchVarTypePragma;

	private AlarmGroupObject _alarmGroupObject;

	private AlarmEnumGenerator _alarmEnumGenerator;

	private string _stMethodGetValueImplementation;

	internal bool ContainsCode => !string.IsNullOrEmpty(MethodGetValueImplementation);

	internal string ValueProviderFbName => string.Format("{0}{1}_ValueProvider", "__Alm_", _alarmGroupObject.MetaObject.Name);

	private string ValueProviderFbDeclaration => string.Format("{{implicit on}}\r\n{0}\r\n{1}FUNCTION_BLOCK {2} IMPLEMENTS {3}IValueProvider\r\n{{implicit off}}\r\n", base.OriginalDataSourceTypeAttribute, _alarmGroupObject.MessageGuidPragma, ValueProviderFbName, "AlarmManager.");

	private string ValueProviderFbImplementation => $"{_alarmGroupObject.MessageGuidPragma};\n";

	private string MethodGetValueDeclaration
	{
		get
		{
			string text = string.Empty;
			IAlarm[] alarms = _alarmGroupObject.Alarms;
			if (alarms != null)
			{
				StringBuilder stringBuilder = new StringBuilder();
				int iTempVarIndex = 0;
				for (int i = 0; i < alarms.Length; i++)
				{
					if (alarms[i].ObservationType is IExpressionObservation)
					{
						stringBuilder.AppendLine($"\ttempVar{iTempVarIndex} : __LAZY;");
						iTempVarIndex++;
					}
				}
				if (CompilerVersions.GE_V35_8)
				{
					if (alarms.Length != 0)
					{
						int num = 2;
						IAlarm obj = alarms[0];
						IAlarm3 val = (IAlarm3)(object)((obj is IAlarm3) ? obj : null);
						if (val == null)
						{
							AddLatchVarTempVarDecl_LT_V35_8(alarms, stringBuilder, ref iTempVarIndex);
						}
						else
						{
							num = val.CountLatchVariables;
						}
						for (int j = 1; j <= num; j++)
						{
							foreach (IAlarm obj2 in alarms)
							{
								val = (IAlarm3)(object)((obj2 is IAlarm3) ? obj2 : null);
								if (val != null && !string.IsNullOrEmpty(val.GetLatchVariable(j)))
								{
									stringBuilder.AppendLine($"\ttempVar{iTempVarIndex} : __LAZY;");
									iTempVarIndex++;
								}
							}
						}
					}
				}
				else
				{
					AddLatchVarTempVarDecl_LT_V35_8(alarms, stringBuilder, ref iTempVarIndex);
				}
				text = stringBuilder.ToString();
			}
			return string.Format("{0}METHOD {1} : __SYSTEM.TYPE_CLASS\r\nVAR_INPUT\r\n\tuiID\t: {2}{4};\r\n\teWhichValue : {2}ConfigurableExpression;\r\n\tpbyBuffer\t: POINTER TO BYTE;\r\n\tiBufferSize\t: INT;\r\nEND_VAR\r\nVAR\r\n\tiSize : INT;\r\n\t{3}\r\nEND_VAR\r\n", _alarmGroupObject.MessageGuidPragma, "GetValue", "AlarmManager.", text, "ALARM_ID");
		}
	}

	private string MethodGetValueImplementation
	{
		get
		{
			if (_stMethodGetValueImplementation == null)
			{
				StringBuilder stringBuilder = new StringBuilder();
				IEditorPositionCalculator editorPositionCalculator = (IEditorPositionCalculator)(object)new EditorPositionCalculator();
				IAlarm[] alarms = _alarmGroupObject.Alarms;
				if (CompilerVersions.GE_V35_5)
				{
					stringBuilder.AppendLine(_alarmGroupObject.MessageGuidPragma);
				}
				int iTempVarIndex = 0;
				stringBuilder.AppendLine(string.Format("{0} := __SYSTEM.TYPE_CLASS.TYPE_NONE;", "GetValue"));
				stringBuilder.AppendLine("CASE eWhichValue OF");
				AppendObservedExpressions(alarms, editorPositionCalculator, ref iTempVarIndex, stringBuilder);
				if (CompilerVersions.GE_V35_8)
				{
					AppendLatchVariables_GE_V35_8(alarms, editorPositionCalculator, ref iTempVarIndex, stringBuilder);
				}
				else
				{
					AppendLatchVariable1_LT_V35_8(alarms, editorPositionCalculator, ref iTempVarIndex, stringBuilder);
					AppendLatchVariable2_LT_V35_8(alarms, editorPositionCalculator, ref iTempVarIndex, stringBuilder);
				}
				stringBuilder.AppendLine("END_CASE");
				_stMethodGetValueImplementation = stringBuilder.ToString();
			}
			return _stMethodGetValueImplementation;
		}
	}

	internal ValueProviderGenerator(AlarmGroupObject alarmGroupObject, AlarmEnumGenerator alarmEnumGenerator)
	{
		_alarmGroupObject = alarmGroupObject;
		_alarmEnumGenerator = alarmEnumGenerator;
		StringBuilder stringBuilder = new StringBuilder();
		stringBuilder.Append("{{IF ");
		for (int i = 0; i < LATCHVAR_TYPES.Length; i++)
		{
			if (0 < i)
			{
				stringBuilder.Append(" OR ");
			}
			stringBuilder.Append("(hastype (variable: {0}, ").Append(LATCHVAR_TYPES[i]).Append("))");
		}
		if (CompilerVersions.GE_V35_10)
		{
			stringBuilder.Append(" OR (hastype (variable: {0}, STRING, FALSE))");
			stringBuilder.Append(" OR (hastype (variable: {0}, WSTRING, FALSE))");
		}
		stringBuilder.Append("}}");
		_stLatchVarTypePragma = stringBuilder.ToString();
	}

	private void AddLatchVarTempVarDecl_LT_V35_8(IAlarm[] alarms, StringBuilder sb, ref int iTempVarIndex)
	{
		for (int i = 0; i < alarms.Length; i++)
		{
			if (!string.IsNullOrEmpty(alarms[i].LatchVariable1))
			{
				sb.AppendLine($"\ttempVar{iTempVarIndex} : __LAZY;");
				iTempVarIndex++;
			}
		}
		for (int j = 0; j < alarms.Length; j++)
		{
			if (!string.IsNullOrEmpty(alarms[j].LatchVariable2))
			{
				sb.AppendLine($"\ttempVar{iTempVarIndex} : __LAZY;");
				iTempVarIndex++;
			}
		}
	}

	private void AppendObservedExpressions(IAlarm[] alarms, IEditorPositionCalculator editorPositionCalculator, ref int iTempVarIndex, StringBuilder sb)
	{
		//IL_003f: Unknown result type (might be due to invalid IL or missing references)
		//IL_0052: Unknown result type (might be due to invalid IL or missing references)
		//IL_0057: Unknown result type (might be due to invalid IL or missing references)
		//IL_0059: Unknown result type (might be due to invalid IL or missing references)
		//IL_0078: Expected I4, but got Unknown
		//IL_007d: Unknown result type (might be due to invalid IL or missing references)
		//IL_0083: Unknown result type (might be due to invalid IL or missing references)
		//IL_0089: Unknown result type (might be due to invalid IL or missing references)
		//IL_008f: Unknown result type (might be due to invalid IL or missing references)
		//IL_0095: Unknown result type (might be due to invalid IL or missing references)
		//IL_009b: Unknown result type (might be due to invalid IL or missing references)
		//IL_009c: Unknown result type (might be due to invalid IL or missing references)
		//IL_00b9: Unknown result type (might be due to invalid IL or missing references)
		if (alarms == null)
		{
			return;
		}
		sb.AppendLine(string.Format("{0}ConfigurableExpression.ObservedExpression:", "AlarmManager."));
		string enumName = _alarmEnumGenerator.EnumName;
		sb.AppendLine("CASE uiID OF");
		for (int i = 0; i < alarms.Length; i++)
		{
			EditorPosition val = (EditorPosition)0;
			IObservationType observationType = alarms[i].ObservationType;
			IExpressionObservation val2 = (IExpressionObservation)(object)((observationType is IExpressionObservation) ? observationType : null);
			if (val2 != null)
			{
				ObservationType type = ((IObservationType)val2).Type;
				switch ((int)type)
				{
				case 0:
					val = (EditorPosition)102;
					break;
				case 1:
					val = (EditorPosition)105;
					break;
				case 2:
					val = (EditorPosition)109;
					break;
				case 3:
					val = (EditorPosition)113;
					break;
				case 4:
					val = (EditorPosition)119;
					break;
				case 5:
					val = (EditorPosition)125;
					break;
				}
				if ((int)val != 0 && !string.IsNullOrEmpty(val2.Expression))
				{
					AppendAssignments(alarms[i], val2.Expression, enumName, (AlarmProperty)3, editorPositionCalculator, val, ref iTempVarIndex, sb, null);
				}
			}
		}
		sb.AppendLine("END_CASE;");
	}

	private void AppendLatchVariable1_LT_V35_8(IAlarm[] alarms, IEditorPositionCalculator editorPositionCalculator, ref int iTempVarIndex, StringBuilder sb)
	{
		if (alarms == null)
		{
			return;
		}
		sb.AppendLine(string.Format("{0}ConfigurableExpression.LatchVar1:", "AlarmManager."));
		string enumName = _alarmEnumGenerator.EnumName;
		sb.AppendLine("CASE uiID OF");
		for (int i = 0; i < alarms.Length; i++)
		{
			if (!string.IsNullOrEmpty(alarms[i].LatchVariable1))
			{
				AppendAssignments(alarms[i], alarms[i].LatchVariable1, enumName, (AlarmProperty)8, editorPositionCalculator, (EditorPosition)0, ref iTempVarIndex, sb, _stLatchVarTypePragma);
			}
		}
		sb.AppendLine("END_CASE;");
	}

	private void AppendLatchVariable2_LT_V35_8(IAlarm[] alarms, IEditorPositionCalculator editorPositionCalculator, ref int iTempVarIndex, StringBuilder sb)
	{
		if (alarms == null)
		{
			return;
		}
		sb.AppendLine(string.Format("{0}ConfigurableExpression.LatchVar2:", "AlarmManager."));
		string enumName = _alarmEnumGenerator.EnumName;
		sb.AppendLine("CASE uiID OF");
		for (int i = 0; i < alarms.Length; i++)
		{
			if (!string.IsNullOrEmpty(alarms[i].LatchVariable2))
			{
				AppendAssignments(alarms[i], alarms[i].LatchVariable2, enumName, (AlarmProperty)9, editorPositionCalculator, (EditorPosition)0, ref iTempVarIndex, sb, _stLatchVarTypePragma);
			}
		}
		sb.AppendLine("END_CASE;");
	}

	private void AppendLatchVariables_GE_V35_8(IAlarm[] alarms, IEditorPositionCalculator editorPositionCalculator, ref int iTempVarIndex, StringBuilder sb)
	{
		//IL_00e6: Unknown result type (might be due to invalid IL or missing references)
		//IL_00f3: Unknown result type (might be due to invalid IL or missing references)
		//IL_010c: Unknown result type (might be due to invalid IL or missing references)
		//IL_00f9: Unknown result type (might be due to invalid IL or missing references)
		//IL_0103: Unknown result type (might be due to invalid IL or missing references)
		if (alarms == null || alarms.Length == 0)
		{
			return;
		}
		int countLatchVariables = Utils.GetCountLatchVariables(alarms);
		for (int i = 1; i <= countLatchVariables; i++)
		{
			sb.AppendLine($"{i}:");
			string enumName = _alarmEnumGenerator.EnumName;
			sb.AppendLine("CASE uiID OF");
			for (int j = 0; j < alarms.Length; j++)
			{
				IAlarm obj = alarms[j];
				IAlarm3 val = (IAlarm3)(object)((obj is IAlarm3) ? obj : null);
				if (val == null)
				{
					switch (i)
					{
					case 1:
						if (!string.IsNullOrEmpty(alarms[j].LatchVariable2))
						{
							AppendAssignments(alarms[j], alarms[j].LatchVariable1, enumName, (AlarmProperty)8, editorPositionCalculator, (EditorPosition)0, ref iTempVarIndex, sb, _stLatchVarTypePragma);
						}
						break;
					case 2:
						if (!string.IsNullOrEmpty(alarms[j].LatchVariable2))
						{
							AppendAssignments(alarms[j], alarms[j].LatchVariable2, enumName, (AlarmProperty)9, editorPositionCalculator, (EditorPosition)0, ref iTempVarIndex, sb, _stLatchVarTypePragma);
						}
						break;
					}
				}
				else
				{
					string latchVariable = val.GetLatchVariable(i);
					if (!string.IsNullOrEmpty(latchVariable))
					{
						AlarmProperty val2 = (AlarmProperty)0;
						AppendAssignments(alarms[j], latchVariable, enumName, (AlarmProperty)(i switch
						{
							1 => 8, 
							2 => 9, 
							_ => 11 + i - 3, 
						}), editorPositionCalculator, (EditorPosition)0, ref iTempVarIndex, sb, _stLatchVarTypePragma);
					}
				}
			}
			sb.AppendLine("END_CASE;");
		}
	}

	private void AppendAssignments(IAlarm alarm, string stExpression, string stEnumName, AlarmProperty column, IEditorPositionCalculator editorPositionCalculator, EditorPosition editorPosition, ref int iTempVarIndex, StringBuilder sb, string stTypePragma)
	{
		//IL_0029: Unknown result type (might be due to invalid IL or missing references)
		//IL_0041: Unknown result type (might be due to invalid IL or missing references)
		//IL_0046: Unknown result type (might be due to invalid IL or missing references)
		//IL_0047: Unknown result type (might be due to invalid IL or missing references)
		//IL_0049: Unknown result type (might be due to invalid IL or missing references)
		//IL_004a: Unknown result type (might be due to invalid IL or missing references)
		sb.AppendLine($"{stEnumName}.{_alarmEnumGenerator.GetEnumMemberName(alarm.ID)} : ");
		int columnIndex = APEnvironment.AlarmTableColumns.GetColumnIndex(column);
		EditorPosition val = editorPositionCalculator.CalculateEditorPosition((EmbeddedSubelement)3, alarm.ID.GetHashCode(), (byte)columnIndex);
		string errorPositionPragma = Utils.GetErrorPositionPragma((EditorPosition)(editorPosition | val));
		string arg = $"tempVar{iTempVarIndex}";
		sb.AppendLine($"\t{arg} := {errorPositionPragma}{stExpression};");
		string arg2 = $"SIZEOF({errorPositionPragma}{stExpression})";
		if (CompilerVersions.GE_V35_9)
		{
			arg2 = $"UINT_TO_INT({arg2})";
		}
		sb.AppendLine($"\tiSize := MIN(iBufferSize, {arg2});");
		sb.AppendLine(string.Format("\t{0}SysMem.SysMemCpy(pbyBuffer, ADR(tempVar{1}), INT_TO_UDINT(iSize));", "AlarmManager.", iTempVarIndex));
		if (!string.IsNullOrEmpty(stTypePragma))
		{
			sb.AppendLine(string.Format(stTypePragma, arg));
		}
		sb.AppendLine($"\tGetValue := __TYPEOF({errorPositionPragma}{stExpression});");
		iTempVarIndex++;
		if (!string.IsNullOrEmpty(stTypePragma))
		{
			sb.AppendLine("{ELSE}");
			sb.Append(_alarmGroupObject.MessageGuidPragma);
			sb.AppendLine(errorPositionPragma);
			sb.AppendLine(Utils.GetCompileErrorPragma(string.Format(Strings.InvalidLatchVarType_Error, stExpression)));
			sb.AppendLine("{END_IF}");
		}
	}

	internal string GenerateCode(List<List<string>> codeTables)
	{
		if (string.IsNullOrEmpty(MethodGetValueImplementation))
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
			xmlTextWriter.WriteAttributeString("id", _alarmGroupObject.LanguageModelData.ValueProviderGuid.ToString());
			xmlTextWriter.WriteAttributeString("name", ValueProviderFbName);
			xmlTextWriter.WriteStartElement("interface");
			xmlTextWriter.WriteString(base.DataSourceHiddenItemAttribute);
			xmlTextWriter.WriteString(Utils.AttributeNoPrecompileChecks);
			xmlTextWriter.WriteRaw(ValueProviderFbDeclaration);
			xmlTextWriter.WriteEndElement();
			xmlTextWriter.WriteStartElement("body");
			xmlTextWriter.WriteRaw(ValueProviderFbImplementation);
			xmlTextWriter.WriteEndElement();
			xmlTextWriter.WriteEndElement();
			xmlTextWriter.WriteStartElement("method");
			xmlTextWriter.WriteAttributeString("id", _alarmGroupObject.LanguageModelData.MethodGetValueGuid.ToString());
			xmlTextWriter.WriteAttributeString("pou-id", _alarmGroupObject.LanguageModelData.ValueProviderGuid.ToString());
			xmlTextWriter.WriteAttributeString("name", "GetValue");
			xmlTextWriter.WriteStartElement("interface");
			xmlTextWriter.WriteRaw(MethodGetValueDeclaration);
			xmlTextWriter.WriteEndElement();
			Utils.AddMethodImplementation(MethodGetValueImplementation, xmlTextWriter, codeTables);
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
