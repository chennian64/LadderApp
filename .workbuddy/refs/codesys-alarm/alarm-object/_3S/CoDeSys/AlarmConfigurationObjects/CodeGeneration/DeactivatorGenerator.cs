using System;
using System.Collections.Generic;
using System.IO;
using System.Text;
using System.Xml;

namespace _3S.CoDeSys.AlarmConfigurationObjects.CodeGeneration;

internal sealed class DeactivatorGenerator
{
	private const string METHOD_IS_DEACTIVATED = "IsDeactivated";

	private AlarmGroupObject _alarmGroupObject;

	private AlarmEnumGenerator _alarmEnumGenerator;

	private string _stMethodIsDeactivatedImplementation;

	internal bool ContainsCode => !string.IsNullOrEmpty(MethodIsDeactivatedImplementation);

	internal string DeactivatorFbName => string.Format("{0}{1}_Deactivator", "__Alm_", _alarmGroupObject.MetaObject.Name);

	private string DeactivatorFbDeclaration => string.Format("{{implicit on}}\r\n{0}FUNCTION_BLOCK {1} IMPLEMENTS {2}IDeactivator\r\n{{implicit off}}\r\n", _alarmGroupObject.MessageGuidPragma, DeactivatorFbName, "AlarmManager.");

	private string DeactivatorFbImplementation => $"{_alarmGroupObject.MessageGuidPragma};\n";

	private string MethodIsDeactivatedDeclaration => string.Format("{0}METHOD {1} : BOOL\r\nVAR_INPUT\r\n\tuiID\t: {2}{3};\r\nEND_VAR\r\n", _alarmGroupObject.MessageGuidPragma, "IsDeactivated", "AlarmManager.", "ALARM_ID");

	private string MethodIsDeactivatedImplementation
	{
		get
		{
			if (_stMethodIsDeactivatedImplementation == null)
			{
				StringBuilder stringBuilder = new StringBuilder();
				IAlarm[] alarms = _alarmGroupObject.Alarms;
				if (alarms != null)
				{
					string enumName = _alarmEnumGenerator.EnumName;
					for (int i = 0; i < alarms.Length; i++)
					{
						if (!string.IsNullOrEmpty(alarms[i].Deactivation))
						{
							stringBuilder.AppendLine(Utils.GetErrorPositionPragma(alarms[i], (AlarmProperty)1));
							stringBuilder.AppendLine($"{enumName}.{_alarmEnumGenerator.GetEnumMemberName(alarms[i].ID)} : ");
							stringBuilder.AppendFormat("\tIsDeactivated := {0}{1};\n", Utils.GetErrorPositionPragma(alarms[i], (AlarmProperty)4), alarms[i].Deactivation);
						}
					}
				}
				_stMethodIsDeactivatedImplementation = stringBuilder.ToString();
				if (!string.IsNullOrEmpty(_stMethodIsDeactivatedImplementation))
				{
					string arg = string.Empty;
					if (CompilerVersions.GE_V35_5)
					{
						arg = _alarmGroupObject.MessageGuidPragma;
					}
					_stMethodIsDeactivatedImplementation = $"{arg}CASE uiID OF\r\n{_stMethodIsDeactivatedImplementation}\r\nEND_CASE;";
				}
			}
			return _stMethodIsDeactivatedImplementation;
		}
	}

	internal DeactivatorGenerator(AlarmGroupObject alarmGroupObject, AlarmEnumGenerator alarmEnumGenerator)
	{
		_alarmGroupObject = alarmGroupObject;
		_alarmEnumGenerator = alarmEnumGenerator;
	}

	internal string GenerateCode(List<List<string>> codeTables)
	{
		if (string.IsNullOrEmpty(MethodIsDeactivatedImplementation))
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
			xmlTextWriter.WriteAttributeString("id", _alarmGroupObject.LanguageModelData.DeactivatorGuid.ToString());
			xmlTextWriter.WriteAttributeString("name", DeactivatorFbName);
			xmlTextWriter.WriteStartElement("interface");
			xmlTextWriter.WriteRaw(DeactivatorFbDeclaration);
			xmlTextWriter.WriteEndElement();
			xmlTextWriter.WriteStartElement("body");
			xmlTextWriter.WriteRaw(DeactivatorFbImplementation);
			xmlTextWriter.WriteEndElement();
			xmlTextWriter.WriteEndElement();
			xmlTextWriter.WriteStartElement("method");
			Guid empty = Guid.Empty;
			xmlTextWriter.WriteAttributeString("id", ((!CompilerVersions.GE_V35_1) ? _alarmGroupObject.LanguageModelData.DeactivatorMethodIsDeactivatedGuid_LT_3_5_1_0 : _alarmGroupObject.LanguageModelData.DeactivatorMethodIsDeactivatedGuid_GE_3_5_1_0).ToString());
			xmlTextWriter.WriteAttributeString("pou-id", _alarmGroupObject.LanguageModelData.DeactivatorGuid.ToString());
			xmlTextWriter.WriteAttributeString("name", "IsDeactivated");
			xmlTextWriter.WriteStartElement("interface");
			xmlTextWriter.WriteRaw(MethodIsDeactivatedDeclaration);
			xmlTextWriter.WriteEndElement();
			Utils.AddMethodImplementation(MethodIsDeactivatedImplementation, xmlTextWriter, codeTables);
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
