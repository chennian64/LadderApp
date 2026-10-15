#define DEBUG
using System;
using System.Collections.Generic;
using System.Diagnostics;
using System.IO;
using System.Linq;
using System.Text;
using System.Xml;
using _3S.CoDeSys.ActionObject;
using _3S.CoDeSys.Core;
using _3S.CoDeSys.Core.Components;
using _3S.CoDeSys.Core.LanguageModel;
using _3S.CoDeSys.Core.Objects;
using _3S.CoDeSys.TransitionObject;

namespace _3S.CoDeSys.CFCObject;

[TypeGuid("{F13D20A6-591C-4CA8-9A3D-8574380B6BCC}")]
[StorageVersion("3.5.7.0")]
public class CFCParameterInitializationMethodObject : GenericObject2, IFCParameterInitializationMethodGenerator, IObject, IGenericObject, IArchivable, ICloneable, IComparable, ILanguageModelProvider, IStructuredLanguageModelProvider
{
	[DefaultSerialization("GuidPOU")]
	[StorageVersion("3.5.7.0")]
	[StorageIgnorable]
	[DefaultDuplication(/*Could not decode attribute arguments.*/)]
	private Guid _guidPOU;

	[DefaultSerialization("GuidParentObject")]
	[StorageVersion("3.5.7.0")]
	[StorageIgnorable]
	[DefaultDuplication(/*Could not decode attribute arguments.*/)]
	private Guid _guidParentObject;

	[DefaultSerialization("MethodName")]
	[StorageVersion("3.5.7.0")]
	[StorageIgnorable]
	[DefaultDuplication(/*Could not decode attribute arguments.*/)]
	private string _stMethodName;

	[DefaultSerialization("ReturnType")]
	[StorageVersion("3.5.7.0")]
	[StorageIgnorable]
	[DefaultDuplication(/*Could not decode attribute arguments.*/)]
	private string _stReturnType;

	private IEnumerable<ICFCParameter2> _parameters;

	private IMetaObject _mo;

	public IMetaObject MetaObject
	{
		get
		{
			return _mo;
		}
		set
		{
		}
	}

	public Guid Namespace => _mo.Namespace;

	public bool CanRename => false;

	public IEmbeddedObject[] EmbeddedObjects => null;

	public IUniqueIdGenerator UniqueIdGenerator => null;

	public Guid POUGuid
	{
		get
		{
			return _guidPOU;
		}
		set
		{
			_guidPOU = value;
		}
	}

	public string MethodName
	{
		get
		{
			return _stMethodName;
		}
		set
		{
			_stMethodName = value;
		}
	}

	public string ReturnType
	{
		get
		{
			return _stReturnType;
		}
		set
		{
			_stReturnType = value;
		}
	}

	public bool CheckName(string stName)
	{
		return true;
	}

	public void HandleRenamed()
	{
	}

	public string GetPositionText(long nPosition)
	{
		return string.Empty;
	}

	public string GetContentString(ref long nPosition, ref int nLength, bool bWord)
	{
		return string.Empty;
	}

	public bool AcceptsParentObject(IObject parentObject)
	{
		return false;
	}

	public bool AcceptsChildObject(Type childObjectType)
	{
		return false;
	}

	public int CheckRelationships(IObject parentObject, IObject[] childObjects)
	{
		return 0;
	}

	public string GetLanguageModel()
	{
		return string.Empty;
	}

	public ILanguageModel GetStructuredLanguageModel(ILanguageModelBuilder lmbuilder)
	{
		//IL_02da: Unknown result type (might be due to invalid IL or missing references)
		if (!(lmbuilder is ILanguageModelBuilder3))
		{
			return null;
		}
		if (_parameters == null)
		{
			throw new Exception("The parameters have not been initalized, yet.");
		}
		if (_mo == null)
		{
			throw new Exception("The ownerobject set has not been initalized, yet.");
		}
		if (Common.AvoidImprovedParameterInitialization(_mo.Object))
		{
			return null;
		}
		if (string.IsNullOrEmpty(_stMethodName))
		{
			throw new ArgumentNullException("stMethodName has not been initalized, yet.");
		}
		if (string.IsNullOrEmpty(_stReturnType))
		{
			throw new ArgumentNullException("stReturnType has not been initalized, yet.");
		}
		if (APEnvironment.CompilerVersionMgr.CompilerVersionGreaterEq((ushort)3, (ushort)5, (ushort)7, (ushort)0) && _parameters.Any())
		{
			Common.GetDeviceApplicationGuids(_mo.ProjectHandle, _mo.ObjectGuid, out var deviceGuid, out var applicationGuid);
			ILanguageModel val = lmbuilder.CreateLanguageModel(applicationGuid, deviceGuid, _mo.ObjectGuid, string.Empty);
			StringWriter stringWriter = new StringWriter();
			XmlWriter xmlWriter = new XmlTextWriter(stringWriter);
			xmlWriter.WriteStartElement("language-model");
			Debug.WriteLine(_guidPOU.ToString());
			xmlWriter.WriteStartElement("pou");
			xmlWriter.WriteAttributeString("id", _guidPOU.ToString());
			xmlWriter.WriteAttributeString("name", _stMethodName);
			xmlWriter.WriteAttributeString("object-id", _guidPOU.ToString());
			string arg = string.Format("{{attribute '{0}' := '{1}'}}", CompileAttributes.ATTRIBUTE_SIGNATURE_FLAG, "256");
			string value = string.Format("\r\n\t\t\t\t\t{{attribute 'hide'}}\r\n\t\t\t\t\t{2}\r\n\t\t\t\t\t{{implicit on}}\r\n\t\t\t\t\tMETHOD {0} : {1}\r\n\t\t\t\t\tVAR_INPUT\r\n\t\t\t\t\tEND_VAR\r\n\t\t\t\t\t", _stMethodName, _stReturnType, arg);
			xmlWriter.WriteElementString("interface", value);
			StringBuilder stringBuilder = new StringBuilder();
			_ = string.Empty;
			long num = -1L;
			foreach (ICFCParameter2 item in _parameters.OrderBy((ICFCParameter2 p) => p.Instance))
			{
				object owner = ((ICFCItem)item).OwningList.Owner;
				ICFCElement val2 = (ICFCElement)((owner is ICFCElement) ? owner : null);
				if (val2 != null)
				{
					if (num != ((ICFCItem)val2).Id)
					{
						num = ((ICFCItem)val2).Id;
					}
				}
				else
				{
					Debug.Assert(condition: false);
				}
				Debug.Assert(num != -1);
				ICFCParameter2 val3 = item;
				if (val3 != null)
				{
					if (string.IsNullOrEmpty(val3.Instance))
					{
						throw new Exception("Instance has not been set, yet.");
					}
					if (!string.IsNullOrEmpty(((ICFCParameter)val3).Value))
					{
						string value2 = $"{$"{{p {num}}}"}{val3.Instance}.{((ICFCParameter)val3).Identifier} := {((ICFCParameter)val3).Value};";
						stringBuilder.AppendLine(value2);
					}
				}
			}
			xmlWriter.WriteElementString("body", stringBuilder.ToString());
			xmlWriter.WriteEndElement();
			xmlWriter.WriteEndElement();
			ILanguageModel val4 = ((ILanguageModelBuilder)(ILanguageModelBuilder3)lmbuilder).CreateLanguageModelOfXml(stringWriter.ToString(), (List<List<string>>)null);
			Guid parentObjectGuid = ((typeof(IActionObject).IsAssignableFrom(((object)_mo.Object).GetType()) || typeof(ITransitionObject).IsAssignableFrom(((object)_mo.Object).GetType())) ? _mo.ParentObjectGuid : _mo.ObjectGuid);
			if (val4 != null && val4.Pous != null)
			{
				ILMPOU val5 = val4.Pous.FirstOrDefault();
				if (val5 != null)
				{
					val5.ParentObjectGuid = parentObjectGuid;
					val5.MessageGuid = _mo.ObjectGuid;
					val5.InhibitOnlineChange = false;
					val.AddPou(val5);
				}
			}
			return val;
		}
		return null;
	}

	public void Initialize(Guid guidPOU, string stMethodeName, string stReturnType, IEnumerable<ICFCParameter2> parameters, IMetaObject mo)
	{
		if (string.IsNullOrEmpty(stMethodeName))
		{
			throw new ArgumentNullException("stMethodName");
		}
		if (string.IsNullOrEmpty(stReturnType))
		{
			throw new ArgumentNullException("stReturnType");
		}
		if (mo == null)
		{
			throw new ArgumentNullException("mo");
		}
		_mo = mo;
		if (_guidPOU == Guid.Empty || _guidParentObject != _mo.ObjectGuid)
		{
			_guidPOU = guidPOU;
			_guidParentObject = _mo.ObjectGuid;
		}
		_stMethodName = stMethodeName;
		_stReturnType = stReturnType;
		_parameters = parameters;
	}
}
