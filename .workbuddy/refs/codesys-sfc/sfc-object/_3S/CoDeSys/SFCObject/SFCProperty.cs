using System;
using _3S.CoDeSys.Core;
using _3S.CoDeSys.Core.Components;
using _3S.CoDeSys.Core.Objects;
using _3S.CoDeSys.Utilities;

namespace _3S.CoDeSys.SFCObject;

[TypeGuid("{58548D2C-F1B1-453d-9195-66C94E2A3AE0}")]
[StorageVersion("3.3.0.0")]
public class SFCProperty : GenericObject2, ISFCProperty2, ISFCProperty, IObjectProperty, IGenericObject, IArchivable, ICloneable, IComparable
{
	[DefaultSerialization("Title")]
	[StorageVersion("3.3.0.0")]
	[DefaultDuplication(/*Could not decode attribute arguments.*/)]
	protected string _stTitle;

	[DefaultSerialization("Company")]
	[StorageVersion("3.3.0.0")]
	[DefaultDuplication(/*Could not decode attribute arguments.*/)]
	protected string _stCompany;

	[DefaultSerialization("Version")]
	[StorageVersion("3.3.0.0")]
	[DefaultDuplication(/*Could not decode attribute arguments.*/)]
	protected string _stVersion;

	[DefaultSerialization("Namespace")]
	[StorageVersion("3.3.0.0")]
	[DefaultDuplication(/*Could not decode attribute arguments.*/)]
	protected string _stNamespace;

	[DefaultSerialization("Flags")]
	[StorageVersion("3.3.0.0")]
	[StorageSaveAsNonGenericCollection("3.3.0.0-3.5.0.255")]
	[DefaultDuplication(/*Could not decode attribute arguments.*/)]
	protected LDictionary<Flags, ISFCPropertyFlagData> _flags = new LDictionary<Flags, ISFCPropertyFlagData>();

	[DefaultSerialization("CalcActiveTransOnly")]
	[StorageVersion("3.3.0.0")]
	[DefaultDuplication(/*Could not decode attribute arguments.*/)]
	protected bool _bCalcActiveTransOnly;

	[DefaultSerialization("UseDefaults")]
	[StorageVersion("3.5.3.0")]
	[StorageIgnorable]
	[DefaultDuplication(/*Could not decode attribute arguments.*/)]
	protected bool _bUseDefaults;

	private LDictionary<Flags, ISFCPropertyFlagData> _flagsGlobal = new LDictionary<Flags, ISFCPropertyFlagData>();

	[DefaultSerialization("SFCErrorAnalyzation")]
	[StorageVersion("3.5.3.40")]
	[StorageDefaultValue(null)]
	[DefaultDuplication(/*Could not decode attribute arguments.*/)]
	protected ISFCPropertyFlagData SFCErrorAnalyzation_ForSerializationOnly
	{
		get
		{
			ISFCPropertyFlagData value = null;
			if (_flags.TryGetValue((Flags)13, out value) && value.Use)
			{
				return value;
			}
			return null;
		}
		set
		{
			_flags[(Flags)13] = value;
		}
	}

	[DefaultSerialization("SFCErrorAnalyzationTable")]
	[StorageVersion("3.5.3.40")]
	[StorageDefaultValue(null)]
	[DefaultDuplication(/*Could not decode attribute arguments.*/)]
	protected ISFCPropertyFlagData SFCErrorAnalyzationTable_ForSerializationOnly
	{
		get
		{
			ISFCPropertyFlagData value = null;
			if (_flags.TryGetValue((Flags)14, out value) && value.Use)
			{
				return value;
			}
			return null;
		}
		set
		{
			_flags[(Flags)14] = value;
		}
	}

	public static Guid Guid => ((TypeGuidAttribute)typeof(SFCProperty).GetCustomAttributes(typeof(TypeGuidAttribute), inherit: false)[0]).Guid;

	public string LibTitle
	{
		get
		{
			if (_bUseDefaults)
			{
				return DefaultTitle;
			}
			return _stTitle;
		}
		set
		{
			_stTitle = value;
		}
	}

	public string LibCompany
	{
		get
		{
			if (_bUseDefaults)
			{
				return DefaultCompany;
			}
			return _stCompany;
		}
		set
		{
			_stCompany = value;
		}
	}

	public string LibVersion
	{
		get
		{
			if (_bUseDefaults)
			{
				return DefaultVersion;
			}
			return _stVersion;
		}
		set
		{
			_stVersion = value;
		}
	}

	public string LibNamespace
	{
		get
		{
			if (_bUseDefaults)
			{
				return DefaultNamespace;
			}
			return _stNamespace;
		}
		set
		{
			_stNamespace = value;
		}
	}

	public bool CalcActiveTransOnly
	{
		get
		{
			if (_bUseDefaults)
			{
				return DefaultCalcActiveTransOnly;
			}
			return _bCalcActiveTransOnly;
		}
		set
		{
			_bCalcActiveTransOnly = value;
		}
	}

	public bool UseDefaults
	{
		get
		{
			return _bUseDefaults;
		}
		set
		{
			_bUseDefaults = value;
		}
	}

	public string DefaultTitle => OptionsHelper.LibraryTitle;

	public string DefaultCompany => OptionsHelper.LibraryCompany;

	public string DefaultVersion => OptionsHelper.LibraryVersion;

	public string DefaultNamespace => OptionsHelper.LibraryNamespace;

	public bool DefaultCalcActiveTransOnly => OptionsHelper.CalcActiveTransOnly;

	public SFCProperty()
	{
		SetEmptyDefaults();
	}

	public ISFCPropertyFlagData GetFlagData(Flags flag)
	{
		//IL_0028: Unknown result type (might be due to invalid IL or missing references)
		//IL_000e: Unknown result type (might be due to invalid IL or missing references)
		//IL_0033: Unknown result type (might be due to invalid IL or missing references)
		//IL_0019: Unknown result type (might be due to invalid IL or missing references)
		ISFCPropertyFlagData value;
		if (_bUseDefaults)
		{
			if (!_flagsGlobal.TryGetValue(flag, out value))
			{
				return AddFlagGlobal(flag);
			}
		}
		else if (!_flags.TryGetValue(flag, out value))
		{
			return AddFlagDefault(flag, bEmpty: true);
		}
		return value;
	}

	public void AssignFlagPropertiesFrom(ISFCProperty source)
	{
		GetFlagData((Flags)9).AssignFrom(source.GetFlagData((Flags)9));
		GetFlagData((Flags)0).AssignFrom(source.GetFlagData((Flags)0));
		GetFlagData((Flags)5).AssignFrom(source.GetFlagData((Flags)5));
		GetFlagData((Flags)8).AssignFrom(source.GetFlagData((Flags)8));
		GetFlagData((Flags)7).AssignFrom(source.GetFlagData((Flags)7));
		GetFlagData((Flags)1).AssignFrom(source.GetFlagData((Flags)1));
		GetFlagData((Flags)4).AssignFrom(source.GetFlagData((Flags)4));
		GetFlagData((Flags)3).AssignFrom(source.GetFlagData((Flags)3));
		GetFlagData((Flags)2).AssignFrom(source.GetFlagData((Flags)2));
		GetFlagData((Flags)10).AssignFrom(source.GetFlagData((Flags)10));
		GetFlagData((Flags)11).AssignFrom(source.GetFlagData((Flags)11));
		GetFlagData((Flags)6).AssignFrom(source.GetFlagData((Flags)6));
		GetFlagData((Flags)13).AssignFrom(source.GetFlagData((Flags)13));
		GetFlagData((Flags)14).AssignFrom(source.GetFlagData((Flags)14));
	}

	public void SetToCurrentDefaults()
	{
		SetBuildToCurrentDefaults();
		SetFlagsToCurrentDefaults();
	}

	public void SetBuildToCurrentDefaults()
	{
		SetBuildOptionsToDefaults(bEmpty: false);
	}

	public void SetFlagsToCurrentDefaults()
	{
		AddFlagDefaults(bClear: true, bEmpty: false);
	}

	private void SetEmptyDefaults()
	{
		SetBuildOptionsToDefaults(bEmpty: true);
		AddFlagDefaults(bClear: true, bEmpty: true);
	}

	private ISFCPropertyFlagData AddFlagDefault(Flags flag, bool bEmpty)
	{
		//IL_0006: Unknown result type (might be due to invalid IL or missing references)
		//IL_001a: Unknown result type (might be due to invalid IL or missing references)
		//IL_002c: Unknown result type (might be due to invalid IL or missing references)
		//IL_0040: Unknown result type (might be due to invalid IL or missing references)
		if (!_flags.TryGetValue(flag, out var value))
		{
			SFCPropertyFlagData sFCPropertyFlagData = new SFCPropertyFlagData();
			sFCPropertyFlagData.Use = !bEmpty && OptionsHelper.GetFlagUse(flag);
			sFCPropertyFlagData.Declare = !bEmpty && OptionsHelper.GetFlagDeclare(flag);
			_flags.Add(flag, (ISFCPropertyFlagData)(object)sFCPropertyFlagData);
			return (ISFCPropertyFlagData)(object)sFCPropertyFlagData;
		}
		return value;
	}

	private ISFCPropertyFlagData AddFlagGlobal(Flags flag)
	{
		//IL_0006: Unknown result type (might be due to invalid IL or missing references)
		//IL_0017: Unknown result type (might be due to invalid IL or missing references)
		//IL_0023: Unknown result type (might be due to invalid IL or missing references)
		//IL_0034: Unknown result type (might be due to invalid IL or missing references)
		if (!_flagsGlobal.TryGetValue(flag, out var value))
		{
			SFCPropertyFlagData sFCPropertyFlagData = new SFCPropertyFlagData();
			sFCPropertyFlagData.Use = OptionsHelper.GetFlagUse(flag);
			sFCPropertyFlagData.Declare = OptionsHelper.GetFlagDeclare(flag);
			_flagsGlobal.Add(flag, (ISFCPropertyFlagData)(object)sFCPropertyFlagData);
			return (ISFCPropertyFlagData)(object)sFCPropertyFlagData;
		}
		return value;
	}

	private void SetBuildOptionsToDefaults(bool bEmpty)
	{
		if (!bEmpty)
		{
			LibTitle = DefaultTitle;
			LibCompany = DefaultCompany;
			LibVersion = DefaultVersion;
			LibNamespace = DefaultNamespace;
			CalcActiveTransOnly = DefaultCalcActiveTransOnly;
		}
		else
		{
			LibTitle = OptionsHelper.DEFAULT_LIBTITLE;
			LibCompany = OptionsHelper.DEFAULT_LIBCOMPANY;
			LibVersion = OptionsHelper.DEFAULT_LIBVERSION;
			LibNamespace = OptionsHelper.DEFAULT_LIBNAMESPACE;
			CalcActiveTransOnly = OptionsHelper.DEFAULT_CALCACTIVETRANSONLY;
		}
	}

	private void AddFlagDefaults(bool bClear, bool bEmpty)
	{
		if (bClear)
		{
			_flags.Clear();
		}
		AddFlagDefault((Flags)9, bEmpty);
		AddFlagDefault((Flags)0, bEmpty);
		AddFlagDefault((Flags)5, bEmpty);
		AddFlagDefault((Flags)8, bEmpty);
		AddFlagDefault((Flags)7, bEmpty);
		AddFlagDefault((Flags)1, bEmpty);
		AddFlagDefault((Flags)4, bEmpty);
		AddFlagDefault((Flags)3, bEmpty);
		AddFlagDefault((Flags)2, bEmpty);
		AddFlagDefault((Flags)10, bEmpty);
		AddFlagDefault((Flags)11, bEmpty);
		AddFlagDefault((Flags)6, bEmpty);
		if (Common.UseAnalyzationFeature)
		{
			AddFlagDefault((Flags)13, bEmpty);
			AddFlagDefault((Flags)14, bEmpty);
		}
	}

	public override object GetSerializableValue(string stValueName, IArchiveVersionInfo info, IArchiveReporter reporter)
	{
		switch (stValueName)
		{
		case "Flags":
		{
			if (info == null || !(info.GetTargetVersion((object)this) < new Version(3, 5, 3, 0)))
			{
				break;
			}
			LDictionary<Flags, ISFCPropertyFlagData> lDictionary = (_bUseDefaults ? new LDictionary<Flags, ISFCPropertyFlagData>(_flagsGlobal) : new LDictionary<Flags, ISFCPropertyFlagData>(_flags));
			if (info.GetTargetVersion((object)this) < new Version(3, 5, 2, 0))
			{
				if (lDictionary.ContainsKey((Flags)13))
				{
					lDictionary.Remove((Flags)13);
				}
				if (lDictionary.ContainsKey((Flags)14))
				{
					lDictionary.Remove((Flags)14);
				}
				return lDictionary;
			}
			break;
		}
		case "CalcActiveTransOnly":
			if (info != null && info.GetTargetVersion((object)this) < new Version(3, 5, 3, 0))
			{
				return CalcActiveTransOnly;
			}
			break;
		case "Title":
			if (info != null && info.GetTargetVersion((object)this) < new Version(3, 5, 3, 0))
			{
				return LibTitle;
			}
			break;
		case "Company":
			if (info != null && info.GetTargetVersion((object)this) < new Version(3, 5, 3, 0))
			{
				return LibCompany;
			}
			break;
		case "Version":
			if (info != null && info.GetTargetVersion((object)this) < new Version(3, 5, 3, 0))
			{
				return LibVersion;
			}
			break;
		case "Namespace":
			if (info != null && info.GetTargetVersion((object)this) < new Version(3, 5, 3, 0))
			{
				return LibNamespace;
			}
			break;
		}
		return ((GenericObject2)this).GetSerializableValue(stValueName, info, reporter);
	}
}
