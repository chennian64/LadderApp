using System.Collections.Generic;
using System.IO;
using System.Text;
using System.Xml;
using _3S.CoDeSys.Core.Objects;

namespace _3S.CoDeSys.AlarmConfigurationObjects.CodeGeneration;

internal sealed class AlarmGroupInternalEnumGenerator : AbstractEnumGenerator
{
	private AlarmConfigurationObject _alarmConfigurationObject;

	private AlarmGroupObject[] _alarmGroups;

	internal string EnumName
	{
		get
		{
			string result = "Alm_AlarmConfiguration_Alarmgroup_InternalIDs";
			if (base.CodegenerationForDataSource)
			{
				result = $"Alm_{base.FullyQualifiedApplicationName}_AlarmConfiguration_Alarmgroup_InternalIDs";
			}
			return result;
		}
	}

	private string EnumDeclaration
	{
		get
		{
			StringBuilder stringBuilder = new StringBuilder();
			if (base.CodegenerationForDataSource)
			{
				stringBuilder.AppendLine("{implicit on}");
			}
			stringBuilder.AppendLine(string.Format("{0}{{attribute 'qualified_only'}}{3}\r\n{2}\r\nTYPE {1}:\r\n(", _alarmConfigurationObject.MessageGuidPragma, EnumName, GetEnumIdentifyingAttribute("0D8627CB-D7F3-46D3-B633-AB5D4B0C47E6"), Utils.AttributeGeneratedIfNecessary));
			bool flag = false;
			if (_alarmGroups != null)
			{
				Dictionary<uint, object> dictionary = new Dictionary<uint, object>();
				for (int i = 0; i < _alarmGroups.Length; i++)
				{
					if (!dictionary.ContainsKey(_alarmGroups[i].InternalID))
					{
						dictionary.Add(_alarmGroups[i].InternalID, null);
						if (0 < i)
						{
							stringBuilder.Append(",");
						}
						stringBuilder.AppendLine($"{GetEnumMemberName((IAlarmGroupObject)(object)_alarmGroups[i])} := {_alarmGroups[i].InternalID}");
						flag = true;
					}
				}
			}
			if (!flag)
			{
				stringBuilder.AppendLine("ID_NoAlarmGroups");
			}
			stringBuilder.AppendLine("\r\n) UDINT;\r\nEND_TYPE");
			if (base.CodegenerationForDataSource)
			{
				stringBuilder.AppendLine("{implicit off}");
			}
			return stringBuilder.ToString();
		}
	}

	internal AlarmGroupInternalEnumGenerator(AlarmConfigurationObject alarmConfigurationObject, AlarmGroupObject[] alarmGroups, string stPrefix)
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
			xmlTextWriter.WriteAttributeString("id", _alarmConfigurationObject.LanguageModelData.AlarmgroupInternalIDEnumGuid.ToString());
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
