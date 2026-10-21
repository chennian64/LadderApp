using System.Collections.Generic;
using System.IO;
using System.Text;
using System.Xml;
using _3S.CoDeSys.Core.Objects;

namespace _3S.CoDeSys.AlarmConfigurationObjects.CodeGeneration;

internal sealed class AlarmEnumGenerator : AbstractEnumGenerator
{
	private AlarmGroupObject _alarmGroupObject;

	internal string EnumName
	{
		get
		{
			IMetaObject metaObject = _alarmGroupObject.MetaObject;
			string result = string.Format("{0}{1}_Alarm_IDs", "Alm_", metaObject.Name);
			if (CompilerVersions.GE_V35_1 && base.CodegenerationForDataSource)
			{
				result = string.Format("{0}{1}_{2}_Alarm_IDs", "Alm_", base.FullyQualifiedApplicationName, metaObject.Name);
			}
			return result;
		}
	}

	private string EnumDeclaration
	{
		get
		{
			StringBuilder stringBuilder = new StringBuilder();
			if (CompilerVersions.GE_V35_1 && base.CodegenerationForDataSource)
			{
				stringBuilder.AppendLine("{implicit on}");
			}
			stringBuilder.AppendLine(string.Format("{0}{{attribute 'qualified_only'}}\r\n{2}\r\nTYPE {1}:\r\n(", _alarmGroupObject.MessageGuidPragma, EnumName, GetEnumIdentifyingAttribute("43FE0B64-671E-4699-A719-A163A9383E89")));
			IAlarm[] alarms = _alarmGroupObject.Alarms;
			if (alarms != null)
			{
				for (int i = 0; i < alarms.Length; i++)
				{
					if (0 < i)
					{
						stringBuilder.Append(",");
					}
					stringBuilder.AppendLine(Utils.GetErrorPositionPragma(alarms[i], (AlarmProperty)1));
					stringBuilder.AppendLine(GetEnumMemberName(alarms[i].ID));
				}
			}
			stringBuilder.AppendLine("\r\n) UINT;\r\nEND_TYPE");
			if (CompilerVersions.GE_V35_1 && base.CodegenerationForDataSource)
			{
				stringBuilder.AppendLine("{implicit off}");
			}
			return stringBuilder.ToString();
		}
	}

	internal AlarmEnumGenerator(AlarmGroupObject alarmGroupObject, string stPrefix)
		: base((IObject)(object)alarmGroupObject, stPrefix)
	{
		_alarmGroupObject = alarmGroupObject;
	}

	internal string GetEnumMemberName(string stAlarmID)
	{
		return $"ID_{stAlarmID}";
	}

	internal string GenerateCode(List<List<string>> codeTables)
	{
		StringWriter stringWriter = null;
		XmlTextWriter xmlTextWriter = null;
		try
		{
			stringWriter = new StringWriter();
			xmlTextWriter = new XmlTextWriter(stringWriter);
			xmlTextWriter.WriteStartElement("data-type");
			xmlTextWriter.WriteAttributeString("id", _alarmGroupObject.LanguageModelData.AlarmIDEnumGuid.ToString());
			xmlTextWriter.WriteAttributeString("name", EnumName);
			xmlTextWriter.WriteStartElement("interface");
			xmlTextWriter.WriteString(Utils.AttributeNoPrecompileChecks);
			xmlTextWriter.WriteRaw(EnumDeclaration);
			xmlTextWriter.WriteEndElement();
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
