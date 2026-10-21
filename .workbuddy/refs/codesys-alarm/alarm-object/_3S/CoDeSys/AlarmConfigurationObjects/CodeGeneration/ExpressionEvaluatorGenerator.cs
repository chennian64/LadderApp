using System.Collections.Generic;
using System.IO;
using System.Text;
using System.Xml;
using _3S.CoDeSys.AlarmConfigurationObjects.CodeGeneration.LibraryIdentifiers;

namespace _3S.CoDeSys.AlarmConfigurationObjects.CodeGeneration;

internal sealed class ExpressionEvaluatorGenerator : OriginalDataSourceTypeGenerator
{
	private const string METHOD_IS_TRUE = "IsTrue";

	private AlarmGroupObject _alarmGroupObject;

	private AlarmEnumGenerator _alarmEnumGenerator;

	private string _stMethodIsTrueImplementation;

	internal bool ContainsCode => !string.IsNullOrEmpty(MethodIsTrueImplementation);

	internal string ExpressionEvaluatorFbName => string.Format("{0}{1}_ExpressionEvaluator", "__Alm_", _alarmGroupObject.MetaObject.Name);

	private string ExpressionEvaluatorFbDeclaration => string.Format("{{implicit on}}\r\n{0}\r\n{1}FUNCTION_BLOCK {2} IMPLEMENTS {3}IExpressionEvaluator\r\n{{implicit off}}\r\n", base.OriginalDataSourceTypeAttribute, _alarmGroupObject.MessageGuidPragma, ExpressionEvaluatorFbName, "AlarmManager.");

	private string ExpressionEvaluatorFbImplementation => $"{_alarmGroupObject.MessageGuidPragma};\n";

	private string MethodIsTrueDeclaration
	{
		get
		{
			NamespacePrefixedLibraryIdentifiers namespacePrefixedLibraryIdentifiers = new NamespacePrefixedLibraryIdentifiers();
			return string.Format("{0}METHOD {1} : BOOL\r\nVAR_INPUT\r\n\tuiID\t: {2}{3};\r\n\teCurrState : {4};\r\nEND_VAR\r\n", _alarmGroupObject.MessageGuidPragma, "IsTrue", "AlarmManager.", "ALARM_ID", namespacePrefixedLibraryIdentifiers.AlarmState);
		}
	}

	private string MethodIsTrueImplementation
	{
		get
		{
			//IL_0169: Expected O, but got Unknown
			//IL_0169: Unknown result type (might be due to invalid IL or missing references)
			//IL_016b: Unknown result type (might be due to invalid IL or missing references)
			//IL_016d: Unknown result type (might be due to invalid IL or missing references)
			//IL_0170: Expected I8, but got Unknown
			//IL_0172: Unknown result type (might be due to invalid IL or missing references)
			//IL_017b: Unknown result type (might be due to invalid IL or missing references)
			//IL_0180: Unknown result type (might be due to invalid IL or missing references)
			//IL_0182: Unknown result type (might be due to invalid IL or missing references)
			//IL_0185: Expected I8, but got Unknown
			//IL_0064: Unknown result type (might be due to invalid IL or missing references)
			//IL_0083: Unknown result type (might be due to invalid IL or missing references)
			//IL_0088: Unknown result type (might be due to invalid IL or missing references)
			//IL_008a: Unknown result type (might be due to invalid IL or missing references)
			//IL_00a5: Expected I4, but got Unknown
			//IL_00aa: Unknown result type (might be due to invalid IL or missing references)
			//IL_00b1: Unknown result type (might be due to invalid IL or missing references)
			//IL_00b8: Unknown result type (might be due to invalid IL or missing references)
			//IL_00bf: Unknown result type (might be due to invalid IL or missing references)
			//IL_00c6: Unknown result type (might be due to invalid IL or missing references)
			//IL_00c8: Unknown result type (might be due to invalid IL or missing references)
			//IL_0125: Unknown result type (might be due to invalid IL or missing references)
			//IL_012a: Unknown result type (might be due to invalid IL or missing references)
			//IL_0142: Unknown result type (might be due to invalid IL or missing references)
			//IL_015c: Unknown result type (might be due to invalid IL or missing references)
			if (_stMethodIsTrueImplementation == null)
			{
				StringBuilder stringBuilder = new StringBuilder();
				IEditorPositionCalculator val = (IEditorPositionCalculator)(object)new EditorPositionCalculator();
				IAlarm[] alarms = _alarmGroupObject.Alarms;
				if (alarms != null)
				{
					string enumName = _alarmEnumGenerator.EnumName;
					if (CompilerVersions.GE_V35_5)
					{
						stringBuilder.AppendLine(_alarmGroupObject.MessageGuidPragma);
					}
					stringBuilder.AppendLine("CASE uiID OF");
					for (int i = 0; i < alarms.Length; i++)
					{
						EditorPosition val2 = (EditorPosition)0;
						IObservationType observationType = alarms[i].ObservationType;
						IExpressionObservation val3 = (IExpressionObservation)(object)((observationType is IExpressionObservation) ? observationType : null);
						if (observationType == null)
						{
							continue;
						}
						ObservationType type = observationType.Type;
						switch ((int)type)
						{
						case 0:
							val2 = (EditorPosition)102;
							break;
						case 1:
							val2 = (EditorPosition)105;
							break;
						case 2:
							val2 = (EditorPosition)109;
							break;
						case 3:
							val2 = (EditorPosition)113;
							break;
						case 4:
							val2 = (EditorPosition)119;
							break;
						}
						if ((int)val2 == 0 || val3 == null)
						{
							continue;
						}
						IHysteresisSupportingObservation val4 = (IHysteresisSupportingObservation)(object)((val3 is IHysteresisSupportingObservation) ? val3 : null);
						stringBuilder.AppendLine($"{enumName}.{_alarmEnumGenerator.GetEnumMemberName(alarms[i].ID)} : ");
						int columnIndex = APEnvironment.AlarmTableColumns.GetColumnIndex((AlarmProperty)3);
						EditorPosition val5 = val.CalculateEditorPosition((EmbeddedSubelement)3, alarms[i].ID.GetHashCode(), (byte)columnIndex);
						string text = null;
						string arg = null;
						string text2 = null;
						try
						{
							arg = val3.GetLanguageModelContribution(_alarmGroupObject.MessageGuidPragma, val5);
							if (val4 != null)
							{
								text2 = val4.GetHysteresisConsideringExpression(_alarmGroupObject.MessageGuidPragma, val5);
							}
						}
						catch (IncompleteConfigurationException val6)
						{
							IncompleteConfigurationException val7 = val6;
							long num = val2 | val5;
							if ((int)val7.EditorPosition != 0)
							{
								num = val7.EditorPosition | val5;
							}
							text = Utils.GetErrorPositionPragma((EditorPosition)num) + Utils.GetPrecompileErrorPragma(Strings.IncompleteAlarmConfiguration_Error);
						}
						if (text == null)
						{
							if (!string.IsNullOrEmpty(text2))
							{
								stringBuilder.AppendLine(string.Format("IF eCurrState = {0}AlarmState.Active THEN", "AlarmManager."));
								stringBuilder.AppendLine($"\tIsTrue := {text2};");
								stringBuilder.AppendLine("ELSE");
							}
							stringBuilder.AppendLine($"\tIsTrue := {arg};");
							if (!string.IsNullOrEmpty(text2))
							{
								stringBuilder.AppendLine("END_IF");
							}
						}
						else
						{
							stringBuilder.AppendLine(text);
						}
					}
					stringBuilder.AppendLine("END_CASE;");
				}
				_stMethodIsTrueImplementation = stringBuilder.ToString();
			}
			return _stMethodIsTrueImplementation;
		}
	}

	internal ExpressionEvaluatorGenerator(AlarmGroupObject alarmGroupObject, AlarmEnumGenerator alarmEnumGenerator)
	{
		_alarmGroupObject = alarmGroupObject;
		_alarmEnumGenerator = alarmEnumGenerator;
	}

	internal string GenerateCode(List<List<string>> codeTables)
	{
		if (string.IsNullOrEmpty(MethodIsTrueImplementation))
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
			xmlTextWriter.WriteAttributeString("id", _alarmGroupObject.LanguageModelData.ExpressionEvaluatorGuid.ToString());
			xmlTextWriter.WriteAttributeString("name", ExpressionEvaluatorFbName);
			xmlTextWriter.WriteStartElement("interface");
			xmlTextWriter.WriteString(base.DataSourceHiddenItemAttribute);
			xmlTextWriter.WriteString(Utils.AttributeNoPrecompileChecks);
			xmlTextWriter.WriteRaw(ExpressionEvaluatorFbDeclaration);
			xmlTextWriter.WriteEndElement();
			xmlTextWriter.WriteStartElement("body");
			xmlTextWriter.WriteRaw(ExpressionEvaluatorFbImplementation);
			xmlTextWriter.WriteEndElement();
			xmlTextWriter.WriteEndElement();
			xmlTextWriter.WriteStartElement("method");
			xmlTextWriter.WriteAttributeString("id", _alarmGroupObject.LanguageModelData.MethodIsTrueGuid.ToString());
			xmlTextWriter.WriteAttributeString("pou-id", _alarmGroupObject.LanguageModelData.ExpressionEvaluatorGuid.ToString());
			xmlTextWriter.WriteAttributeString("name", "IsTrue");
			xmlTextWriter.WriteStartElement("interface");
			xmlTextWriter.WriteRaw(MethodIsTrueDeclaration);
			xmlTextWriter.WriteEndElement();
			Utils.AddMethodImplementation(MethodIsTrueImplementation, xmlTextWriter, codeTables);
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
