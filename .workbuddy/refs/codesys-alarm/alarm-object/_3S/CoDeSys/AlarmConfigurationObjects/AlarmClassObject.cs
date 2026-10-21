using System;
using System.Collections.Generic;
using _3S.CoDeSys.AlarmConfigurationObjects.AlarmClass;
using _3S.CoDeSys.AlarmConfigurationObjects.CodeGeneration;
using _3S.CoDeSys.Core;
using _3S.CoDeSys.Core.Components;
using _3S.CoDeSys.Core.LanguageModel;
using _3S.CoDeSys.Core.Objects;
using _3S.CoDeSys.DataSourceObject;
using _3S.CoDeSys.ImagePool;
using _3S.CoDeSys.ObjectManagerUtilities;

namespace _3S.CoDeSys.AlarmConfigurationObjects;

[TypeGuid("{B8B46F61-C7C1-4259-87E4-26FE674798F9}")]
[StorageVersion("3.4.3.0")]
internal class AlarmClassObject : AbstractAlarmClassObject, ILanguageModelProvider3, ILanguageModelProvider2, ILanguageModelProvider, ITextualDataSourceLanguageModelProvider, IHasExpression
{
	[DefaultSerialization("LanguageModelData")]
	[StorageVersion("3.4.3.0")]
	[DefaultDuplication(/*Could not decode attribute arguments.*/)]
	private AlarmClassLanguageModelData _alarmClassLanguageModelData = new AlarmClassLanguageModelData();

	public override Guid Namespace => Guids.ALARM_CLASS_NAMESPACE;

	public virtual bool NeedsContextForLanguageModelProvision => false;

	internal AlarmClassLanguageModelData LanguageModelData => _alarmClassLanguageModelData;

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

	public AlarmClassObject()
	{
		//IL_001d: Unknown result type (might be due to invalid IL or missing references)
		//IL_0027: Expected O, but got Unknown
		APEnvironment.LanguageModelMgr.SignatureChanged += new SignatureChangedEventHandler(OnSignatureChanged);
	}

	~AlarmClassObject()
	{
		APEnvironment.LanguageModelMgr.SignatureChanged -= new SignatureChangedEventHandler(OnSignatureChanged);
	}

	private void OnSignatureChanged(object sender, SignatureChangedEventArgs e)
	{
		//IL_0008: Unknown result type (might be due to invalid IL or missing references)
		//IL_000d: Invalid comparison between I4 and Unknown
		//IL_00af: Unknown result type (might be due to invalid IL or missing references)
		if (103 != (int)e.OldSignature.POUType)
		{
			return;
		}
		bool flag = false;
		IAlarmNotificationAction[] notificationActions = base.NotificationActions;
		for (int i = 0; i < notificationActions.Length; i++)
		{
			if (flag)
			{
				break;
			}
			if (notificationActions[i].Executable is CallNotifiable callNotifiable)
			{
				flag = callNotifiable.UsesAdditionalParameterStructure(e.OldSignature);
			}
		}
		if (!flag || _metaObject == null)
		{
			return;
		}
		IMetaObject val = null;
		try
		{
			val = ((_metaObject == null || !_metaObject.IsToModify) ? ((IObjectManager)APEnvironment.ObjectMgr).GetObjectToModify(_metaObject.ProjectHandle, _metaObject.ObjectGuid) : _metaObject);
		}
		catch (Exception)
		{
		}
		if (val == null)
		{
			return;
		}
		notificationActions = ((IAlarmClassObject)val.Object).NotificationActions;
		for (int i = 0; i < notificationActions.Length; i++)
		{
			if (notificationActions[i].Executable is CallNotifiable callNotifiable2 && callNotifiable2.UsesAdditionalParameterStructure(e.OldSignature))
			{
				callNotifiable2.UpdateAdditionalParameterStructure(e.OldSignature, e.NewSignature);
			}
		}
		((IObjectManager)APEnvironment.ObjectMgr).SetObject(val, true, (object)null);
	}

	public virtual string GetLanguageModel2(out List<List<string>> codeTables)
	{
		codeTables = new List<List<string>>();
		return DoGetLanguageModel(codeTables, string.Empty, string.Empty, null);
	}

	public virtual string GetLanguageModel()
	{
		return DoGetLanguageModel(null, null, null, null);
	}

	public virtual string GetLanguageModel(string stPrefix, string stAppPath, ICollection<IDutEntryMember> dutMembers)
	{
		return DoGetLanguageModel(null, stPrefix, stAppPath, dutMembers);
	}

	private string DoGetLanguageModel(List<List<string>> codeTables, string stPrefix, string stAppPath, ICollection<IDutEntryMember> dutMembers)
	{
		EventListener.CheckVisuRelevantAlarmObjectChanged(((object)this).GetType(), _metaObject.ProjectHandle, _metaObject.ObjectGuid, _metaObject.ObjectGuid);
		return new AlarmClassSTCodeGenerator(this, stPrefix, stAppPath, dutMembers).GetLanguageModel(codeTables);
	}

	internal static ICollection<IAlarmFontDescription> GetFontsOfDisplayOptions(ICollection<IObject> alarmClasses, int iPrimaryProjectHandel, Guid guidApplication)
	{
		Dictionary<IAlarmFontDescription, object> dictionary = new Dictionary<IAlarmFontDescription, object>();
		foreach (IObject alarmClass in alarmClasses)
		{
			if (!(alarmClass is AlarmClassObject alarmClassObject))
			{
				continue;
			}
			ICollection<IAlarmFontDescription> fontsOfDisplayOptions = alarmClassObject.GetFontsOfDisplayOptions(iPrimaryProjectHandel, guidApplication);
			if (fontsOfDisplayOptions == null)
			{
				continue;
			}
			foreach (IAlarmFontDescription item in fontsOfDisplayOptions)
			{
				object value = null;
				if (!dictionary.TryGetValue(item, out value))
				{
					dictionary.Add(item, null);
				}
			}
		}
		return dictionary.Keys;
	}

	private ICollection<IAlarmFontDescription> GetFontsOfDisplayOptions(int iPrimaryProjectHandel, Guid guidApplication)
	{
		//IL_003d: Unknown result type (might be due to invalid IL or missing references)
		//IL_0040: Unknown result type (might be due to invalid IL or missing references)
		//IL_006b: Unknown result type (might be due to invalid IL or missing references)
		//IL_0075: Expected I4, but got Unknown
		List<IAlarmFontDescription> list = null;
		Dictionary<IAlarmFontDescription, object> dictionary = new Dictionary<IAlarmFontDescription, object>();
		AlarmFontDescription key = new AlarmFontDescription("Arial", 12f, 0);
		dictionary.Add((IAlarmFontDescription)(object)key, null);
		AlarmState[] array = (AlarmState[])(object)new AlarmState[4]
		{
			default(AlarmState),
			(AlarmState)2,
			(AlarmState)4,
			(AlarmState)3
		};
		foreach (AlarmState alarmState in array)
		{
			IDisplayOptions displayOptions = GetDisplayOptions(alarmState);
			if (displayOptions != null && !string.IsNullOrEmpty(displayOptions.FontName))
			{
				AlarmFontDescription key2 = new AlarmFontDescription(displayOptions.FontName, displayOptions.FontSize, (int)displayOptions.Style);
				if (!dictionary.ContainsKey((IAlarmFontDescription)(object)key2))
				{
					dictionary.Add((IAlarmFontDescription)(object)key2, null);
				}
			}
		}
		if (0 < dictionary.Count)
		{
			list = new List<IAlarmFontDescription>();
			list.AddRange(dictionary.Keys);
		}
		return list;
	}

	internal static ICollection<IReferencedImagePool> GetImagePoolsReferencedByDisplayOptions(ICollection<IObject> alarmClasses, int iPrimaryProjectHandel, Guid guidApplication)
	{
		Dictionary<string, IReferencedImagePool> dictionary = new Dictionary<string, IReferencedImagePool>();
		foreach (IObject alarmClass in alarmClasses)
		{
			if (!(alarmClass is AlarmClassObject alarmClassObject))
			{
				continue;
			}
			ICollection<IReferencedImagePool> imagePoolsReferencedByDisplayOptions = alarmClassObject.GetImagePoolsReferencedByDisplayOptions(iPrimaryProjectHandel, guidApplication);
			if (imagePoolsReferencedByDisplayOptions == null)
			{
				continue;
			}
			IReferencedImagePool value = null;
			foreach (IReferencedImagePool item in imagePoolsReferencedByDisplayOptions)
			{
				if (dictionary.TryGetValue(item.ImagePoolName, out value))
				{
					value.AddItemsIfNotExisting(item);
				}
				else
				{
					dictionary.Add(item.ImagePoolName, item);
				}
			}
		}
		return dictionary.Values;
	}

	private ICollection<IReferencedImagePool> GetImagePoolsReferencedByDisplayOptions(int iPrimaryProjectHandel, Guid guidApplication)
	{
		//IL_0022: Unknown result type (might be due to invalid IL or missing references)
		//IL_0025: Unknown result type (might be due to invalid IL or missing references)
		List<IReferencedImagePool> list = null;
		Dictionary<string, IAlarmClassObject> dictionary = new Dictionary<string, IAlarmClassObject>();
		AlarmState[] array = (AlarmState[])(object)new AlarmState[4]
		{
			default(AlarmState),
			(AlarmState)2,
			(AlarmState)4,
			(AlarmState)3
		};
		foreach (AlarmState alarmState in array)
		{
			IDisplayOptions displayOptions = GetDisplayOptions(alarmState);
			if (displayOptions != null && !string.IsNullOrEmpty(displayOptions.BitmapID) && !dictionary.ContainsKey(displayOptions.BitmapID))
			{
				dictionary.Add(displayOptions.BitmapID, (IAlarmClassObject)(object)this);
			}
		}
		if (0 < dictionary.Count)
		{
			Dictionary<string, ReferencedImagePool> dictionary2 = new Dictionary<string, ReferencedImagePool>();
			List<IObject> allObjects = ((IObjectManagerUtilities)APEnvironment.ObjectMgrUtilities).GetAllObjects(iPrimaryProjectHandel, typeof(IImagePoolObject), guidApplication);
			Dictionary<string, IImagePoolObject> dictionary3 = new Dictionary<string, IImagePoolObject>();
			if (allObjects != null)
			{
				foreach (IObject item in allObjects)
				{
					IImagePoolObject val = (IImagePoolObject)(object)((item is IImagePoolObject) ? item : null);
					if (val != null && !dictionary3.ContainsKey(((IObject)val).MetaObject.Name))
					{
						dictionary3.Add(((IObject)val).MetaObject.Name, val);
					}
				}
			}
			IImagePoolObject val2 = null;
			List<IObject> allObjects2 = ((IObjectManagerUtilities)APEnvironment.ObjectMgrUtilities).GetAllObjects(iPrimaryProjectHandel, typeof(IGlobalImagePoolObject));
			if (allObjects2 != null && 1 == allObjects2.Count)
			{
				IObject obj = allObjects2[0];
				val2 = (IImagePoolObject)(object)((obj is IImagePoolObject) ? obj : null);
			}
			foreach (KeyValuePair<string, IAlarmClassObject> item2 in dictionary)
			{
				string key = item2.Key;
				IAlarmClassObject value = item2.Value;
				string text = null;
				string text2 = null;
				IImagePoolObject value2 = null;
				string[] array2 = key.Split('.');
				if (1 == array2.Length)
				{
					value2 = val2;
					text = key;
					text2 = "GlobalImagePool";
				}
				else if (2 == array2.Length)
				{
					text2 = array2[0];
					text = array2[1];
					dictionary3.TryGetValue(text2, out value2);
				}
				if (value2 == null || string.IsNullOrEmpty(text) || string.IsNullOrEmpty(text2))
				{
					continue;
				}
				IImagePoolItem imagePoolItemFromID = value2.GetImagePoolItemFromID(text);
				if (imagePoolItemFromID != null)
				{
					ReferencedImagePool value3 = null;
					if (!dictionary2.TryGetValue(text2, out value3))
					{
						value3 = new ReferencedImagePool(value2);
						dictionary2.Add(text2, value3);
					}
					if (!value3.ContainsImage(text))
					{
						value3.Add(imagePoolItemFromID, value);
					}
				}
			}
			if (0 < dictionary2.Count)
			{
				list = new List<IReferencedImagePool>();
				list.AddRange((IEnumerable<IReferencedImagePool>)(object)dictionary2.Values);
			}
		}
		return list;
	}

	public override void UpdateGuids()
	{
		_alarmClassLanguageModelData = new AlarmClassLanguageModelData();
		base.UpdateGuids();
	}

	public ICollection<string> DetermineExpressions()
	{
		List<string> list = new List<string>();
		IAlarmNotificationAction[] notificationActions = base.NotificationActions;
		if (notificationActions != null && notificationActions.Length != 0)
		{
			for (int i = 0; i < notificationActions.Length; i++)
			{
				if (notificationActions[i] is IHasExpression hasExpression)
				{
					list.AddRange(hasExpression.DetermineExpressions());
				}
			}
		}
		return list;
	}
}
