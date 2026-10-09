using System;
using System.Collections.Specialized;
using _3S.CoDeSys.CommonUtility.GenericValue;
using _3S.CoDeSys.Core.Components;
using _3S.CoDeSys.Utilities;

namespace _3S.CoDeSys.SFCObject;

[TypeGuid("{11E03A9D-FC7B-4112-850C-AE33FB04A2B4}")]
public class SFCAttributeFactory : ISFCAttributeFactory, ISFCLocalizer
{
	private static StringDictionary _localizationSymbol = null;

	private static StringDictionary _localizationMonitoring = null;

	public static readonly Guid GUID_CATEGORY_COMMON = new Guid("{6F37AE05-4D8F-4ddc-9E69-C0E6BD6962C2}");

	public static readonly Guid GUID_CATEGORY_SPECIFIC = new Guid("{1C5C6E05-2BB7-4258-BCEE-FD16A540C63C}");

	public static readonly Guid GUID_CATEGORY_TIMES = new Guid("{D336BA06-8A67-4e6b-9697-50F83BA6BDDE}");

	public static readonly Guid GUID_CATEGORY_ACTIONS = new Guid("{20F0FC67-978D-438b-979F-EEF294F34EE4}");

	public static readonly Guid GUID_ATTRIBUTE_NAME = new Guid("{38391C6D-6D4A-42f8-8EE7-9F45E5ADAFA8}");

	public static readonly Guid GUID_ATTRIBUTE_COMMENT = new Guid("{7D894980-AEEA-405c-A0F6-E2B26429C58F}");

	public static readonly Guid GUID_ATTRIBUTE_EXCLUDE = new Guid("{01580B27-6378-448b-8ECB-0E4B795B58D6}");

	public static readonly Guid GUID_ATTRIBUTE_SYMBOL = new Guid("{BC882C11-1E91-4dd8-A6B8-2075724ED18B}");

	public static readonly Guid GUID_ATTRIBUTE_QUALIFIER = new Guid("{E174FC0D-80B0-4a9e-A530-CA239C249A50}");

	public static readonly Guid GUID_ATTRIBUTE_INITSTEP = new Guid("{6844A48E-46C2-4cc8-A185-A478F3B99CC0}");

	public static readonly Guid GUID_ATTRIBUTE_PARALLEL = new Guid("{23BDAA98-72EC-41f7-817B-9DEDE5697086}");

	public static readonly Guid GUID_ATTRIBUTE_MINTIME = new Guid("{CACF1A68-236E-47c2-B7B1-1CF9199718CB}");

	public static readonly Guid GUID_ATTRIBUTE_MAXTIME = new Guid("{B693554C-1B01-4a8d-AFDE-9E3A46F7465D}");

	public static readonly Guid GUID_ATTRIBUTE_MAINACTION = new Guid("{700A583F-B4D4-43e4-8C14-629C7CD3BEC8}");

	public static readonly Guid GUID_ATTRIBUTE_ENTRYACTION = new Guid("{A6B08BD8-B696-47e3-9CBF-7408B61C9FF8}");

	public static readonly Guid GUID_ATTRIBUTE_EXITACTION = new Guid("{A2621E18-7DE3-4ea6-AE6D-89E9E0B7BEFD}");

	public static readonly Guid GUID_ATTRIBUTE_DUPLICATION = new Guid("{62E1754B-7629-4E63-9CEC-10AE0C536F1F}");

	public static readonly Guid GUID_ATTRIBUTE_MONITORING = new Guid("{8294DF19-5962-4DEE-A874-1051DABB0E3E}");

	public static readonly Guid GUID_ENUMTEMPLATE_SYMBOL = new Guid("{79A4FDD5-C859-4de4-AA8D-C03372C880C2}");

	public static readonly Guid GUID_ENUMTEMPLATE_DUPLICATION = new Guid("{9DFC4417-2275-46E9-83E1-AE0366813CC3}");

	public static readonly Guid GUID_ENUMTEMPLATE_MONITORING = new Guid("{6ECFF51C-9B8F-4338-AAB0-67C2B31B07E9}");

	public static readonly string TOKEN_CATEGORY = "Category";

	public static readonly string TOKEN_ATTRIBUTE = "Attribute";

	public static readonly string TOKEN_TITLE = "Title";

	public static readonly string TOKEN_DESCRIPTION = "Description";

	public static Guid TypeGuid => ((TypeGuidAttribute)typeof(SFCAttributeFactory).GetCustomAttributes(typeof(TypeGuidAttribute), inherit: false)[0]).Guid;

	public ISFCAttributeCategory[] CreateCategories()
	{
		return (ISFCAttributeCategory[])(object)new ISFCAttributeCategory[4]
		{
			CreateCommonCategory(),
			CreateSpecificCategory(),
			CreateTimesCategory(),
			CreateActionsCategory()
		};
	}

	public ISFCAttributeDescription[] CreateAttributeDescriptions()
	{
		return (ISFCAttributeDescription[])(object)new ISFCAttributeDescription[14]
		{
			CreateNameAttribute(),
			CreateCommentAttribute(),
			CreateExcludeAttribute(),
			CreateSymbolAttribute(),
			CreateQualifierAttribute(),
			CreateInitStepAttribute(),
			CreateParallelAttribute(),
			CreateMinTimeAttribute(),
			CreateMaxTimeAttribute(),
			CreateDuplicationAttribute(),
			CreateMonitoringAttribute(),
			CreateMainActionAttribute(),
			CreateEntryActionAttribute(),
			CreateExitActionAttribute()
		};
	}

	public ISFCAttribute[] CreateAttributes(Type type)
	{
		ISFCAttribute[] result = null;
		LList<ISFCAttribute> lList = new LList<ISFCAttribute>();
		if (typeof(ISFCElement).IsAssignableFrom(type))
		{
			IGenericValueFactory val = APEnvironment.CreateGenericValueFactory();
			SFCAttribute sFCAttribute = new SFCAttribute();
			sFCAttribute.AttributeId = GUID_ATTRIBUTE_NAME;
			sFCAttribute.Value = (IGenericValue)(object)val.CreateString();
			lList.Add((ISFCAttribute)(object)sFCAttribute);
			sFCAttribute = new SFCAttribute();
			sFCAttribute.AttributeId = GUID_ATTRIBUTE_COMMENT;
			sFCAttribute.Value = (IGenericValue)(object)val.CreateString();
			lList.Add((ISFCAttribute)(object)sFCAttribute);
			sFCAttribute = new SFCAttribute();
			sFCAttribute.AttributeId = GUID_ATTRIBUTE_EXCLUDE;
			sFCAttribute.Value = (IGenericValue)(object)val.CreateBool();
			sFCAttribute.Value.Default = "FALSE";
			sFCAttribute.Value.Value = sFCAttribute.Value.Default;
			lList.Add((ISFCAttribute)(object)sFCAttribute);
			if (typeof(ISFCStep).IsAssignableFrom(type) || typeof(ISFCActionAssociation).IsAssignableFrom(type) || typeof(ISFCTransition).IsAssignableFrom(type))
			{
				sFCAttribute = new SFCAttribute();
				sFCAttribute.AttributeId = GUID_ATTRIBUTE_SYMBOL;
				IEnumValueTemplate val2 = val.GetEnumValueTemplate(GUID_ENUMTEMPLATE_SYMBOL);
				if (val2 == null)
				{
					IGenericValueTemplate obj = val.CreateTemplate(typeof(IEnumValueTemplate));
					val2 = (IEnumValueTemplate)(object)((obj is IEnumValueTemplate) ? obj : null);
					val2.BaseType = "INT";
					val2.TemplateGuid = GUID_ENUMTEMPLATE_SYMBOL;
					val2.CaseSensitive = false;
					val2.Add("Unspecified", 0L, (string)null);
					val2.Add("None", 1L, (string)null);
					val2.Add("Read", 2L, (string)null);
					val2.Add("Write", 3L, (string)null);
					val2.Add("ReadWrite", 4L, (string)null);
				}
				if (_localizationSymbol == null)
				{
					_localizationSymbol = new StringDictionary();
					for (int i = 0; i < ((IEnumValueBase)val2).Count; i++)
					{
						string displayIdentifierAt = ((IEnumValueBase)val2).GetDisplayIdentifierAt(i);
						_localizationSymbol.Add(displayIdentifierAt, Strings.GetString("EnumValue.Symbol." + displayIdentifierAt));
					}
				}
				val2.LocalizationTable = _localizationSymbol;
				IEnumValue value = val.Create(val2);
				sFCAttribute.Value = (IGenericValue)(object)value;
				sFCAttribute.Value.Default = "0";
				sFCAttribute.Value.Value = sFCAttribute.Value.Default;
				lList.Add((ISFCAttribute)(object)sFCAttribute);
			}
			if (typeof(ISFCStep).IsAssignableFrom(type))
			{
				sFCAttribute = new SFCAttribute();
				sFCAttribute.AttributeId = GUID_ATTRIBUTE_INITSTEP;
				sFCAttribute.Value = (IGenericValue)(object)val.CreateBool();
				sFCAttribute.Value.Default = "FALSE";
				sFCAttribute.Value.Value = sFCAttribute.Value.Default;
				lList.Add((ISFCAttribute)(object)sFCAttribute);
			}
			if (typeof(ISFCStep).IsAssignableFrom(type) || typeof(ISFCTransition).IsAssignableFrom(type))
			{
				sFCAttribute = new SFCAttribute();
				sFCAttribute.AttributeId = GUID_ATTRIBUTE_DUPLICATION;
				sFCAttribute.Value = (IGenericValue)(object)val.CreateBool();
				sFCAttribute.Value.Default = "FALSE";
				sFCAttribute.Value.Value = sFCAttribute.Value.Default;
				lList.Add((ISFCAttribute)(object)sFCAttribute);
			}
			if (typeof(ISFCTransition).IsAssignableFrom(type))
			{
				sFCAttribute = new SFCAttribute();
				sFCAttribute.AttributeId = GUID_ATTRIBUTE_MONITORING;
				IEnumValueTemplate val3 = val.GetEnumValueTemplate(GUID_ENUMTEMPLATE_MONITORING);
				if (val3 == null)
				{
					IGenericValueTemplate obj2 = val.CreateTemplate(typeof(IEnumValueTemplate));
					val3 = (IEnumValueTemplate)(object)((obj2 is IEnumValueTemplate) ? obj2 : null);
					val3.BaseType = "INT";
					val3.TemplateGuid = GUID_ENUMTEMPLATE_MONITORING;
					val3.CaseSensitive = false;
					val3.Add("None", 0L, (string)null);
					val3.Add("Variable", 1L, (string)null);
					val3.Add("Call", 2L, (string)null);
				}
				if (_localizationMonitoring == null)
				{
					_localizationMonitoring = new StringDictionary();
					for (int j = 0; j < ((IEnumValueBase)val3).Count; j++)
					{
						string displayIdentifierAt2 = ((IEnumValueBase)val3).GetDisplayIdentifierAt(j);
						_localizationMonitoring.Add(displayIdentifierAt2, Strings.GetString("EnumValue.Monitoring." + displayIdentifierAt2));
					}
				}
				val3.LocalizationTable = _localizationMonitoring;
				IEnumValue value2 = val.Create(val3);
				sFCAttribute.Value = (IGenericValue)(object)value2;
				sFCAttribute.Value.Default = "0";
				sFCAttribute.Value.Value = sFCAttribute.Value.Default;
				lList.Add((ISFCAttribute)(object)sFCAttribute);
			}
			if (typeof(ISFCStep).IsAssignableFrom(type))
			{
				sFCAttribute = new SFCAttribute();
				sFCAttribute.AttributeId = GUID_ATTRIBUTE_MINTIME;
				sFCAttribute.Value = (IGenericValue)(object)val.CreateString();
				lList.Add((ISFCAttribute)(object)sFCAttribute);
				sFCAttribute = new SFCAttribute();
				sFCAttribute.AttributeId = GUID_ATTRIBUTE_MAXTIME;
				sFCAttribute.Value = (IGenericValue)(object)val.CreateString();
				lList.Add((ISFCAttribute)(object)sFCAttribute);
				sFCAttribute = new SFCAttribute();
				sFCAttribute.AttributeId = GUID_ATTRIBUTE_MAINACTION;
				sFCAttribute.Value = (IGenericValue)(object)val.CreateString();
				lList.Add((ISFCAttribute)(object)sFCAttribute);
				sFCAttribute = new SFCAttribute();
				sFCAttribute.AttributeId = GUID_ATTRIBUTE_ENTRYACTION;
				sFCAttribute.Value = (IGenericValue)(object)val.CreateString();
				lList.Add((ISFCAttribute)(object)sFCAttribute);
				sFCAttribute = new SFCAttribute();
				sFCAttribute.AttributeId = GUID_ATTRIBUTE_EXITACTION;
				sFCAttribute.Value = (IGenericValue)(object)val.CreateString();
				lList.Add((ISFCAttribute)(object)sFCAttribute);
			}
			else if (typeof(ISFCBranch).IsAssignableFrom(type))
			{
				sFCAttribute = new SFCAttribute();
				sFCAttribute.AttributeId = GUID_ATTRIBUTE_PARALLEL;
				sFCAttribute.Value = (IGenericValue)(object)val.CreateBool();
				sFCAttribute.Value.Default = "FALSE";
				sFCAttribute.Value.Value = sFCAttribute.Value.Default;
				lList.Add((ISFCAttribute)(object)sFCAttribute);
			}
			else if (typeof(ISFCActionAssociation).IsAssignableFrom(type))
			{
				sFCAttribute = new SFCAttribute();
				sFCAttribute.AttributeId = GUID_ATTRIBUTE_QUALIFIER;
				sFCAttribute.Value = (IGenericValue)(object)val.CreateString();
				lList.Add((ISFCAttribute)(object)sFCAttribute);
			}
		}
		if (lList.Count > 0)
		{
			result = lList.ToArray();
		}
		return result;
	}

	public string GetLocalizedString(string id)
	{
		return Strings.GetString(id);
	}

	private SFCAttributeCategory CreateCommonCategory()
	{
		return new SFCAttributeCategory
		{
			Id = GUID_CATEGORY_COMMON,
			Identifier = "Common",
			Description = Strings.GetString(TOKEN_CATEGORY + ".Common." + TOKEN_DESCRIPTION),
			ParentCategory = Guid.Empty,
			Factory = TypeGuid
		};
	}

	private SFCAttributeCategory CreateSpecificCategory()
	{
		return new SFCAttributeCategory
		{
			Id = GUID_CATEGORY_SPECIFIC,
			Identifier = "Specific",
			Description = Strings.GetString(TOKEN_CATEGORY + ".Specific." + TOKEN_DESCRIPTION),
			ParentCategory = Guid.Empty,
			Factory = TypeGuid
		};
	}

	private SFCAttributeCategory CreateTimesCategory()
	{
		return new SFCAttributeCategory
		{
			Id = GUID_CATEGORY_TIMES,
			Identifier = "Times",
			Description = Strings.GetString(TOKEN_CATEGORY + ".Times." + TOKEN_DESCRIPTION),
			ParentCategory = GUID_CATEGORY_SPECIFIC,
			Factory = TypeGuid
		};
	}

	private SFCAttributeCategory CreateActionsCategory()
	{
		return new SFCAttributeCategory
		{
			Id = GUID_CATEGORY_ACTIONS,
			Identifier = "Actions",
			Description = Strings.GetString(TOKEN_CATEGORY + ".Actions." + TOKEN_DESCRIPTION),
			ParentCategory = GUID_CATEGORY_SPECIFIC,
			Factory = TypeGuid
		};
	}

	private SFCAttributeDescription CreateInitStepAttribute()
	{
		return new SFCAttributeDescription
		{
			Id = GUID_ATTRIBUTE_INITSTEP,
			ParentCategory = GUID_CATEGORY_SPECIFIC,
			Identifier = "InitStep",
			Description = Strings.GetString(TOKEN_ATTRIBUTE + ".InitStep." + TOKEN_DESCRIPTION),
			Hidden = false,
			ReadOnly = false,
			EditorVisibilityHint = false,
			MultiLineEdit = false
		};
	}

	private SFCAttributeDescription CreateDuplicationAttribute()
	{
		return new SFCAttributeDescription
		{
			Id = GUID_ATTRIBUTE_DUPLICATION,
			ParentCategory = GUID_CATEGORY_SPECIFIC,
			Identifier = "Duplication",
			Description = Strings.GetString(TOKEN_ATTRIBUTE + ".Duplication." + TOKEN_DESCRIPTION),
			Hidden = false,
			ReadOnly = false,
			EditorVisibilityHint = false,
			MultiLineEdit = false
		};
	}

	private SFCAttributeDescription CreateMonitoringAttribute()
	{
		return new SFCAttributeDescription
		{
			Id = GUID_ATTRIBUTE_MONITORING,
			ParentCategory = GUID_CATEGORY_SPECIFIC,
			Identifier = "Monitoring",
			Description = Strings.GetString(TOKEN_ATTRIBUTE + ".Monitoring." + TOKEN_DESCRIPTION),
			Hidden = false,
			ReadOnly = false,
			EditorVisibilityHint = false,
			MultiLineEdit = false
		};
	}

	private SFCAttributeDescription CreateNameAttribute()
	{
		return new SFCAttributeDescription
		{
			Id = GUID_ATTRIBUTE_NAME,
			ParentCategory = GUID_CATEGORY_COMMON,
			Identifier = "Name",
			Description = Strings.GetString(TOKEN_ATTRIBUTE + ".Name." + TOKEN_DESCRIPTION),
			Hidden = false,
			ReadOnly = false,
			EditorVisibilityHint = false,
			MultiLineEdit = false
		};
	}

	private SFCAttributeDescription CreateCommentAttribute()
	{
		return new SFCAttributeDescription
		{
			Id = GUID_ATTRIBUTE_COMMENT,
			ParentCategory = GUID_CATEGORY_COMMON,
			Identifier = "Comment",
			Description = Strings.GetString(TOKEN_ATTRIBUTE + ".Comment." + TOKEN_DESCRIPTION),
			Hidden = false,
			ReadOnly = false,
			EditorVisibilityHint = true,
			MultiLineEdit = true
		};
	}

	private SFCAttributeDescription CreateExcludeAttribute()
	{
		return new SFCAttributeDescription
		{
			Id = GUID_ATTRIBUTE_EXCLUDE,
			ParentCategory = GUID_CATEGORY_COMMON,
			Identifier = "Exclude",
			Description = Strings.GetString(TOKEN_ATTRIBUTE + ".Exclude." + TOKEN_DESCRIPTION),
			Hidden = true,
			ReadOnly = false,
			EditorVisibilityHint = false,
			MultiLineEdit = false
		};
	}

	private SFCAttributeDescription CreateSymbolAttribute()
	{
		return new SFCAttributeDescription
		{
			Id = GUID_ATTRIBUTE_SYMBOL,
			ParentCategory = GUID_CATEGORY_COMMON,
			Identifier = "Symbol",
			Description = Strings.GetString(TOKEN_ATTRIBUTE + ".Symbol." + TOKEN_DESCRIPTION),
			Hidden = false,
			ReadOnly = false,
			EditorVisibilityHint = true,
			MultiLineEdit = false
		};
	}

	private SFCAttributeDescription CreateQualifierAttribute()
	{
		return new SFCAttributeDescription
		{
			Id = GUID_ATTRIBUTE_QUALIFIER,
			ParentCategory = GUID_CATEGORY_SPECIFIC,
			Identifier = "Qualifier",
			Description = Strings.GetString(TOKEN_ATTRIBUTE + ".Qualifier." + TOKEN_DESCRIPTION),
			Hidden = false,
			ReadOnly = false,
			EditorVisibilityHint = false,
			MultiLineEdit = false
		};
	}

	private SFCAttributeDescription CreateParallelAttribute()
	{
		return new SFCAttributeDescription
		{
			Id = GUID_ATTRIBUTE_PARALLEL,
			ParentCategory = GUID_CATEGORY_SPECIFIC,
			Identifier = "Parallel",
			Description = Strings.GetString(TOKEN_ATTRIBUTE + ".Parallel." + TOKEN_DESCRIPTION),
			Hidden = false,
			ReadOnly = false,
			EditorVisibilityHint = false,
			MultiLineEdit = false
		};
	}

	private SFCAttributeDescription CreateMinTimeAttribute()
	{
		return new SFCAttributeDescription
		{
			Id = GUID_ATTRIBUTE_MINTIME,
			ParentCategory = GUID_CATEGORY_TIMES,
			Identifier = "MinTime",
			Description = Strings.GetString(TOKEN_ATTRIBUTE + ".MinTime." + TOKEN_DESCRIPTION),
			Hidden = false,
			ReadOnly = false,
			EditorVisibilityHint = true,
			MultiLineEdit = false
		};
	}

	private SFCAttributeDescription CreateMaxTimeAttribute()
	{
		return new SFCAttributeDescription
		{
			Id = GUID_ATTRIBUTE_MAXTIME,
			ParentCategory = GUID_CATEGORY_TIMES,
			Identifier = "MaxTime",
			Description = Strings.GetString(TOKEN_ATTRIBUTE + ".MaxTime." + TOKEN_DESCRIPTION),
			Hidden = false,
			ReadOnly = false,
			EditorVisibilityHint = true,
			MultiLineEdit = false
		};
	}

	private SFCAttributeDescription CreateMainActionAttribute()
	{
		return new SFCAttributeDescription
		{
			Id = GUID_ATTRIBUTE_MAINACTION,
			ParentCategory = GUID_CATEGORY_ACTIONS,
			Identifier = "MainAction",
			Description = Strings.GetString(TOKEN_ATTRIBUTE + ".MainAction." + TOKEN_DESCRIPTION),
			Hidden = false,
			ReadOnly = false,
			EditorVisibilityHint = true,
			MultiLineEdit = false
		};
	}

	private SFCAttributeDescription CreateEntryActionAttribute()
	{
		return new SFCAttributeDescription
		{
			Id = GUID_ATTRIBUTE_ENTRYACTION,
			ParentCategory = GUID_CATEGORY_ACTIONS,
			Identifier = "EntryAction",
			Description = Strings.GetString(TOKEN_ATTRIBUTE + ".EntryAction." + TOKEN_DESCRIPTION),
			Hidden = false,
			ReadOnly = false,
			EditorVisibilityHint = true,
			MultiLineEdit = false
		};
	}

	private SFCAttributeDescription CreateExitActionAttribute()
	{
		return new SFCAttributeDescription
		{
			Id = GUID_ATTRIBUTE_EXITACTION,
			ParentCategory = GUID_CATEGORY_ACTIONS,
			Identifier = "ExitAction",
			Description = Strings.GetString(TOKEN_ATTRIBUTE + ".ExitAction." + TOKEN_DESCRIPTION),
			Hidden = false,
			ReadOnly = false,
			EditorVisibilityHint = true,
			MultiLineEdit = false
		};
	}
}
