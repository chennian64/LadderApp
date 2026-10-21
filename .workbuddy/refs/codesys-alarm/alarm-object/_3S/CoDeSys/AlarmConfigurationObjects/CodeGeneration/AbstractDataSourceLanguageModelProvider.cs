using System;
using System.Collections.Generic;
using System.IO;
using System.Xml;
using _3S.CoDeSys.ApplicationObject;
using _3S.CoDeSys.Core.Objects;
using _3S.CoDeSys.DataSourceObject;
using _3S.CoDeSys.ObjectManagerUtilities;

namespace _3S.CoDeSys.AlarmConfigurationObjects.CodeGeneration;

internal abstract class AbstractDataSourceLanguageModelProvider : OriginalDataSourceTypeGenerator
{
	private IObject _obj;

	private Guid _gdApplicationObject;

	private string _stPrefix;

	private string _stAppPath;

	private Dictionary<string, IDutEntryMember> _dutMembers;

	protected bool CodegenerationForDataSource => !string.IsNullOrEmpty(_stPrefix);

	protected string PrefixForDataSource
	{
		get
		{
			string result = string.Empty;
			if (CompilerVersions.GE_V35_1 && !string.IsNullOrEmpty(_stPrefix))
			{
				result = $"{_stPrefix}_";
			}
			return result;
		}
	}

	protected string Prefix
	{
		get
		{
			string result = string.Empty;
			if (CompilerVersions.GE_V35_1 && !string.IsNullOrEmpty(_stPrefix))
			{
				result = _stPrefix;
			}
			return result;
		}
	}

	protected string ApplicationPathForDataServer
	{
		get
		{
			if (CompilerVersions.GE_V35_1)
			{
				return _stAppPath;
			}
			return string.Empty;
		}
	}

	protected string AttributeDataSourceLanguageModelProvider
	{
		get
		{
			string result = string.Empty;
			if (CompilerVersions.GE_V35_1)
			{
				string text = _obj.MetaObject.ObjectGuid.ToString();
				text = text.Replace("{", string.Empty).Replace("}", string.Empty);
				result = string.Format("{{attribute '{0}' := '{1}'}}", "DataSourceLanguageModelProvider", text);
			}
			return result;
		}
	}

	protected string AttributeDataSourceIgnoreParent
	{
		get
		{
			string result = string.Empty;
			if (CompilerVersions.GE_V35_1)
			{
				result = string.Format("{{attribute '{0}'}}", "DataSourceIgnoreParent");
			}
			return result;
		}
	}

	protected AbstractDataSourceLanguageModelProvider(string stPrefix, string stAppPath, IObject obj, ICollection<IDutEntryMember> dutMembers)
	{
		_stPrefix = stPrefix;
		_stAppPath = stAppPath;
		if (_stAppPath == null)
		{
			_stAppPath = string.Empty;
		}
		_obj = obj;
		int projectHandle = obj.MetaObject.ProjectHandle;
		Type typeFromHandle = typeof(IApplicationObject);
		IMetaObjectStub val = ((IObjectManagerUtilities)APEnvironment.ObjectMgrUtilities).FindOwningObject(projectHandle, obj.MetaObject.ObjectGuid, typeFromHandle);
		_gdApplicationObject = val.ObjectGuid;
		if (dutMembers == null)
		{
			return;
		}
		_dutMembers = new Dictionary<string, IDutEntryMember>(StringComparer.OrdinalIgnoreCase);
		foreach (IDutEntryMember dutMember in dutMembers)
		{
			_dutMembers.Add(dutMember.GetVariable(), dutMember);
		}
	}

	protected IDutEntryMember GetDutEntryMember(string stVariableName)
	{
		IDutEntryMember value = null;
		if (_dutMembers != null)
		{
			_dutMembers.TryGetValue(stVariableName, out value);
		}
		return value;
	}

	internal string GetLanguageModel(List<List<string>> codeTables)
	{
		StringWriter stringWriter = null;
		XmlTextWriter xmlTextWriter = null;
		try
		{
			stringWriter = new StringWriter();
			xmlTextWriter = new XmlTextWriter(stringWriter);
			if (!CodegenerationForDataSource || CompilerVersions.LT_V35_1)
			{
				xmlTextWriter.WriteStartElement("language-model");
				xmlTextWriter.WriteAttributeString("application-id", _gdApplicationObject.ToString());
				xmlTextWriter.WriteAttributeString("object-id", _obj.MetaObject.ObjectGuid.ToString());
			}
			xmlTextWriter.WriteRaw(GenerateLanguageModel(codeTables));
			if (!CodegenerationForDataSource || CompilerVersions.LT_V35_1)
			{
				xmlTextWriter.WriteEndElement();
			}
		}
		finally
		{
			xmlTextWriter?.Close();
			stringWriter?.Close();
		}
		return stringWriter.ToString();
	}

	protected abstract string GenerateLanguageModel(List<List<string>> codeTables);
}
