using System;
using System.Collections.Generic;
using System.IO;
using System.Xml;
using _3S.CoDeSys.AlarmConfigurationObjects.AlarmClass;
using _3S.CoDeSys.AlarmConfigurationObjects.CodeGeneration;
using _3S.CoDeSys.ApplicationObject;
using _3S.CoDeSys.Core;
using _3S.CoDeSys.Core.Components;
using _3S.CoDeSys.Core.LanguageModel;
using _3S.CoDeSys.Core.Objects;
using _3S.CoDeSys.DataSourceObject;
using _3S.CoDeSys.ObjectManagerUtilities;
using _3S.CoDeSys.Utilities;

namespace _3S.CoDeSys.AlarmConfigurationObjects;

[TypeGuid("{C0A56CE5-14A3-4757-AC56-3EAB44C974B3}")]
[StorageVersion("3.4.3.0")]
public class AlarmConfigurationObject : AlarmConfigurationChildObject, IAlarmConfigurationObject2, IAlarmConfigurationObject, IObject, IGenericObject, IArchivable, ICloneable, IComparable, ILanguageModelProvider3, ILanguageModelProvider2, ILanguageModelProvider, ITextualDataSourceLanguageModelProvider, IUpdateableGuids
{
	private class ChildElementUniqueIdGenerator : DefaultUniqueIdGenerator, IUniqueIdGenerator
	{
		void IUniqueIdGenerator.Reset()
		{
			Reset();
		}

		long IUniqueIdGenerator.GetNext(bool bMarkAsUsed)
		{
			return GetNext(bMarkAsUsed);
		}

		void IUniqueIdGenerator.Use(long nId)
		{
			Use(nId);
		}

		bool IUniqueIdGenerator.IsUsed(long nId)
		{
			return IsUsed(nId);
		}

		void IUniqueIdGenerator.RestoreFromString(string st)
		{
			RestoreFromString(st);
		}

		string IUniqueIdGenerator.StoreToString()
		{
			return StoreToString();
		}
	}

	[DefaultSerialization("LanguageModelData")]
	[StorageVersion("3.4.3.0")]
	[DefaultDuplication(/*Could not decode attribute arguments.*/)]
	private AlarmConfigurationLanguageModelData _alarmConfigurationLanguageModelData = new AlarmConfigurationLanguageModelData();

	private ChildElementUniqueIdGenerator _idGen = new ChildElementUniqueIdGenerator();

	private bool _bInBeforeCompile;

	public Guid Namespace => Guid.Empty;

	public override bool CanRename => false;

	public override IEmbeddedObject[] EmbeddedObjects => null;

	public override IUniqueIdGenerator UniqueIdGenerator => null;

	public bool NeedsContextForLanguageModelProvision => false;

	internal AlarmConfigurationLanguageModelData LanguageModelData => _alarmConfigurationLanguageModelData;

	internal string MessageGuidPragma
	{
		get
		{
			Guid guid = Guid.Empty;
			if (_metaObject != null)
			{
				guid = _metaObject.ObjectGuid;
			}
			return $"{{nobp}}{{messageguid '{guid}'}}\n";
		}
	}

	[DefaultSerialization("UniqueIdGenerator")]
	[StorageVersion("3.4.4.0")]
	[StorageDefaultValue(null)]
	[DefaultDuplication(/*Could not decode attribute arguments.*/)]
	private string UniqueIdGeneratorString
	{
		get
		{
			return _idGen.StoreToString();
		}
		set
		{
			_idGen.RestoreFromString(value);
		}
	}

	private void AddAlarmClass(XmlTextWriter xmlwriter, IAlarmClassObject alarmClass)
	{
		if (alarmClass != null)
		{
			xmlwriter.WriteStartElement("alarmclass");
			xmlwriter.WriteAttributeString("name", ((IObject)alarmClass).MetaObject.Name);
			xmlwriter.WriteAttributeString("priority", XmlConvert.ToString(alarmClass.Priority));
			xmlwriter.WriteEndElement();
		}
	}

	private void AddAlarmGroup(XmlTextWriter xmlwriter, IAlarmGroupObject alarmGroup)
	{
		if (alarmGroup != null)
		{
			xmlwriter.WriteStartElement("alarmgroup");
			xmlwriter.WriteAttributeString("name", ((IObject)alarmGroup).MetaObject.Name);
			int num = 0;
			IAlarm[] alarms = alarmGroup.Alarms;
			if (alarms != null)
			{
				num = alarms.Length;
			}
			xmlwriter.WriteAttributeString("countalarms", XmlConvert.ToString(num));
			string value = string.Empty;
			try
			{
				value = ((IObject)alarmGroup.TextList).MetaObject.Name;
			}
			catch (TextListNotFoundException)
			{
			}
			xmlwriter.WriteAttributeString("textlist", value);
			xmlwriter.WriteEndElement();
		}
	}

	public string GetAlarmConfigurationDescription()
	{
		StringWriter stringWriter = new StringWriter();
		XmlTextWriter xmlTextWriter = new XmlTextWriter(stringWriter);
		xmlTextWriter.WriteStartElement("alarmconfiguration");
		string value = string.Empty;
		_ = Guid.Empty;
		IMetaObjectStub val = ((IObjectManagerUtilities)APEnvironment.ObjectMgrUtilities).FindOwningObject(base.MetaObject.ProjectHandle, base.MetaObject.ObjectGuid, typeof(IApplicationObject));
		if (val != null)
		{
			value = val.Name;
			_ = val.ObjectGuid;
		}
		xmlTextWriter.WriteAttributeString("application", value);
		xmlTextWriter.WriteAttributeString("version", XmlConvert.ToString(1));
		List<IObject> allObjects = ((IObjectManagerUtilities)APEnvironment.ObjectMgrUtilities).GetAllObjects(base.MetaObject.ProjectHandle, typeof(IAlarmGroupObject), base.MetaObject.ObjectGuid);
		List<IObject> allObjects2 = ((IObjectManagerUtilities)APEnvironment.ObjectMgrUtilities).GetAllObjects(base.MetaObject.ProjectHandle, typeof(IAlarmClassObject), base.MetaObject.ObjectGuid);
		if (allObjects2 != null && 0 < allObjects2.Count)
		{
			xmlTextWriter.WriteStartElement("alarmclasses");
			foreach (IObject item in allObjects2)
			{
				AddAlarmClass(xmlTextWriter, (IAlarmClassObject)(object)((item is IAlarmClassObject) ? item : null));
			}
			xmlTextWriter.WriteEndElement();
		}
		if (allObjects != null && 0 < allObjects.Count)
		{
			int iCountLatchVariables = 0;
			int iCountMessages = 0;
			GetNumberOfLatchVariablesAndMessages(out iCountLatchVariables, out iCountMessages);
			xmlTextWriter.WriteStartElement("alarmgroups");
			xmlTextWriter.WriteAttributeString("countlatchvars", XmlConvert.ToString(iCountLatchVariables));
			xmlTextWriter.WriteAttributeString("countmessages", XmlConvert.ToString(iCountMessages));
			foreach (IObject item2 in allObjects)
			{
				AddAlarmGroup(xmlTextWriter, (IAlarmGroupObject)(object)((item2 is IAlarmGroupObject) ? item2 : null));
			}
			xmlTextWriter.WriteEndElement();
		}
		ICollection<IReferencedImagePool> imagePoolsReferencedByDisplayOptions = GetImagePoolsReferencedByDisplayOptions();
		if (imagePoolsReferencedByDisplayOptions != null)
		{
			xmlTextWriter.WriteStartElement("referencedimages");
			foreach (ReferencedImagePool item3 in imagePoolsReferencedByDisplayOptions)
			{
				xmlTextWriter.WriteStartElement("imagepool");
				xmlTextWriter.WriteAttributeString("name", item3.ImagePoolName);
				foreach (ImagePoolItemDescription imagePoolItem in item3.ImagePoolItems)
				{
					xmlTextWriter.WriteStartElement("image");
					xmlTextWriter.WriteAttributeString("id", imagePoolItem.ImageID);
					xmlTextWriter.WriteAttributeString("filename", imagePoolItem.FileName);
					xmlTextWriter.WriteEndElement();
				}
				xmlTextWriter.WriteEndElement();
			}
			xmlTextWriter.WriteEndElement();
		}
		ICollection<IAlarmFontDescription> fontsOfDisplayOptions = GetFontsOfDisplayOptions();
		if (fontsOfDisplayOptions != null)
		{
			xmlTextWriter.WriteStartElement("fonts");
			foreach (IAlarmFontDescription item4 in fontsOfDisplayOptions)
			{
				xmlTextWriter.WriteStartElement("font");
				xmlTextWriter.WriteAttributeString("name", item4.Name);
				xmlTextWriter.WriteAttributeString("height", XmlConvert.ToString(item4.Size));
				xmlTextWriter.WriteAttributeString("flags", XmlConvert.ToString(item4.Style));
				xmlTextWriter.WriteEndElement();
			}
			xmlTextWriter.WriteEndElement();
		}
		xmlTextWriter.WriteEndElement();
		xmlTextWriter.Close();
		return stringWriter.ToString();
	}

	public ICollection<IReferencedImagePool> GetImagePoolsReferencedByDisplayOptions()
	{
		ICollection<IReferencedImagePool> result = null;
		Guid empty = Guid.Empty;
		IMetaObjectStub val = ((IObjectManagerUtilities)APEnvironment.ObjectMgrUtilities).FindOwningObject(base.MetaObject.ProjectHandle, base.MetaObject.ObjectGuid, typeof(IApplicationObject));
		if (val != null)
		{
			empty = val.ObjectGuid;
			List<IObject> allObjects = ((IObjectManagerUtilities)APEnvironment.ObjectMgrUtilities).GetAllObjects(base.MetaObject.ProjectHandle, typeof(IAlarmClassObject), base.MetaObject.ObjectGuid);
			if (allObjects != null && 0 < allObjects.Count)
			{
				result = AlarmClassObject.GetImagePoolsReferencedByDisplayOptions(allObjects, base.MetaObject.ProjectHandle, empty);
			}
		}
		return result;
	}

	private ICollection<IAlarmFontDescription> GetFontsOfDisplayOptions()
	{
		ICollection<IAlarmFontDescription> result = null;
		Guid empty = Guid.Empty;
		IMetaObjectStub val = ((IObjectManagerUtilities)APEnvironment.ObjectMgrUtilities).FindOwningObject(base.MetaObject.ProjectHandle, base.MetaObject.ObjectGuid, typeof(IApplicationObject));
		if (val != null)
		{
			empty = val.ObjectGuid;
			List<IObject> allObjects = ((IObjectManagerUtilities)APEnvironment.ObjectMgrUtilities).GetAllObjects(base.MetaObject.ProjectHandle, typeof(IAlarmClassObject), base.MetaObject.ObjectGuid);
			if (allObjects != null && 0 < allObjects.Count)
			{
				result = AlarmClassObject.GetFontsOfDisplayOptions(allObjects, base.MetaObject.ProjectHandle, empty);
			}
		}
		return result;
	}

	private void GetNumberOfLatchVariablesAndMessages(out int iCountLatchVariables, out int iCountMessages)
	{
		//IL_0093: Unknown result type (might be due to invalid IL or missing references)
		iCountMessages = 0;
		int num = 0;
		_ = Guid.Empty;
		IMetaObjectStub val = ((IObjectManagerUtilities)APEnvironment.ObjectMgrUtilities).FindOwningObject(base.MetaObject.ProjectHandle, base.MetaObject.ObjectGuid, typeof(IApplicationObject));
		if (val != null)
		{
			_ = val.ObjectGuid;
			List<IObject> allObjects = ((IObjectManagerUtilities)APEnvironment.ObjectMgrUtilities).GetAllObjects(base.MetaObject.ProjectHandle, typeof(IAlarmGroupObject), base.MetaObject.ObjectGuid);
			if (allObjects != null && 0 < allObjects.Count)
			{
				foreach (IAlarmGroupObject item in allObjects)
				{
					IAlarm[] alarms = item.Alarms;
					if (alarms == null)
					{
						continue;
					}
					for (int i = 0; i < alarms.Length; i++)
					{
						IAlarm obj = alarms[i];
						IAlarm3 val2 = (IAlarm3)(object)((obj is IAlarm3) ? obj : null);
						if (val2 == null)
						{
							if (!string.IsNullOrEmpty(alarms[i].LatchVariable2))
							{
								num = Math.Max(num, 2);
							}
							else if (!string.IsNullOrEmpty(alarms[i].LatchVariable1))
							{
								num = Math.Max(num, 1);
							}
							iCountMessages = Math.Max(iCountMessages, 1);
							continue;
						}
						iCountMessages = Math.Max(iCountMessages, val2.CountMessages);
						int num2 = val2.CountLatchVariables;
						bool flag = false;
						while (!flag && num2 >= 1)
						{
							if (string.IsNullOrEmpty(val2.GetLatchVariable(num2)))
							{
								num2--;
							}
							else
							{
								flag = true;
							}
						}
						if (flag)
						{
							num = Math.Max(num, num2);
						}
					}
				}
			}
		}
		iCountLatchVariables = num;
	}

	internal void PutLanguageModel()
	{
		if (_metaObject != null)
		{
			try
			{
				_bInBeforeCompile = true;
				((ILanguageModelManager)APEnvironment.LanguageModelMgr).PutLanguageModel((ILanguageModelProvider)(object)this, false);
			}
			finally
			{
				_bInBeforeCompile = false;
			}
		}
	}

	public override bool CheckName(string stName)
	{
		return true;
	}

	public override string GetPositionText(long nPosition)
	{
		return _metaObject.Name;
	}

	public override bool AcceptsParentObject(IObject parentObject)
	{
		return AlarmConfigurationCommon.AcceptsParentObject(parentObject);
	}

	public override bool AcceptsChildObject(Type childObjectType)
	{
		if (typeof(IDatabaseFileAlarmStorageObject).IsAssignableFrom(childObjectType))
		{
			int childObjectCount = ((IObjectManagerUtilities)APEnvironment.ObjectMgrUtilities).GetChildObjectCount((IObject)(object)this, typeof(IDatabaseFileAlarmStorageObject));
			return childObjectCount == 0;
		}
		return true;
	}

	public string GetLanguageModel2(out List<List<string>> codeTables)
	{
		codeTables = new List<List<string>>();
		if (CompilerVersions.GE_V35_8 && !_bInBeforeCompile)
		{
			return null;
		}
		return DoGetLanguageModel(codeTables, null, null, null);
	}

	public string GetLanguageModel()
	{
		return DoGetLanguageModel(null, null, null, null);
	}

	public void UpdateGuids()
	{
		_alarmConfigurationLanguageModelData = new AlarmConfigurationLanguageModelData();
	}

	public string GetLanguageModel(string stPrefix, string stAppPath, ICollection<IDutEntryMember> dutMembers)
	{
		return DoGetLanguageModel(null, stPrefix, stAppPath, dutMembers);
	}

	private string DoGetLanguageModel(List<List<string>> codeTables, string stPrefix, string stAppPath, ICollection<IDutEntryMember> dutMembers)
	{
		return new AlarmConfigurationSTCodeGenerator(this, stPrefix, stAppPath, dutMembers).GetLanguageModel(codeTables);
	}

	internal IUniqueIdGenerator GetChildElementUniqueIdGenerator()
	{
		return (IUniqueIdGenerator)(object)_idGen;
	}
}
