using System.Collections.Generic;
using System.IO;
using System.Text;
using System.Xml;
using _3S.CoDeSys.Core.Objects;

namespace _3S.CoDeSys.AlarmConfigurationObjects.CodeGeneration;

internal sealed class AlarmGroupEnumGenerator : AbstractEnumGenerator
{
	private AlarmConfigurationObject _alarmConfigurationObject;

	private AlarmGroupObject[] _alarmGroups;

	internal string EnumName
	{
		get
		{
			string result = "Alm_AlarmConfiguration_Alarmgroup_IDs";
			if (CompilerVersions.GE_V35_1 && base.CodegenerationForDataSource)
			{
				result = $"Alm_{base.FullyQualifiedApplicationName}_AlarmConfiguration_Alarmgroup_IDs";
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
			stringBuilder.AppendLine(string.Format("{0}{{attribute 'qualified_only'}}{3}\r\n{2}\r\nTYPE {1}:\r\n(", _alarmConfigurationObject.MessageGuidPragma, EnumName, GetEnumIdentifyingAttribute("BE10C9AB-C8D2-477E-840E-881BB4FC7A45"), Utils.AttributeGeneratedIfNecessary));
			bool flag = false;
			if (_alarmGroups != null)
			{
				for (int i = 0; i < _alarmGroups.Length; i++)
				{
					if (0 < i)
					{
						stringBuilder.Append(",");
					}
					stringBuilder.AppendLine(GetEnumMemberName((IAlarmGroupObject)(object)_alarmGroups[i]));
					flag = true;
				}
			}
			if (CompilerVersions.GE_V35_1 && !flag)
			{
				stringBuilder.AppendLine("ID_NoAlarmGroups");
			}
			stringBuilder.AppendLine("\r\n) USINT;\r\nEND_TYPE");
			if (CompilerVersions.GE_V35_1 && base.CodegenerationForDataSource)
			{
				stringBuilder.AppendLine("{implicit off}");
			}
			return stringBuilder.ToString();
		}
	}

	internal AlarmGroupEnumGenerator(AlarmConfigurationObject alarmConfigurationObject, AlarmGroupObject[] alarmGroups, string stPrefix)
		: base((IObject)(object)alarmConfigurationObject, stPrefix)
	{
		_alarmConfigurationObject = alarmConfigurationObject;
		_alarmGroups = alarmGroups;
	}

	internal string GetEnumMemberName(IAlarmGroupObject alarmGroup)
	{
		return $"ID_{((IObject)alarmGroup).MetaObject.Name}";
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
			xmlTextWriter.WriteAttributeString("id", _alarmConfigurationObject.LanguageModelData.AlarmgroupIDEnumGuid.ToString());
			xmlTextWriter.WriteAttributeString("name", EnumName);
			xmlTextWriter.WriteStartElement("interface");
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
