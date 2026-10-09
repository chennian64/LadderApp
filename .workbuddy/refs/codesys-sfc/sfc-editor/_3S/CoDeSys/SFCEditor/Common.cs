#define DEBUG
using System;
using System.Diagnostics;
using System.Drawing;
using System.Linq;
using _3S.CoDeSys.Core;
using _3S.CoDeSys.Core.LanguageModel;
using _3S.CoDeSys.Core.Objects;
using _3S.CoDeSys.Core.Options;
using _3S.CoDeSys.Core.Views;
using _3S.CoDeSys.InputAssistant;
using _3S.CoDeSys.LanguageModelUtilities;
using _3S.CoDeSys.POUObject;
using _3S.CoDeSys.SFCObject;
using _3S.CoDeSys.TransitionObject;
using _3S.CoDeSys.Utilities;

namespace _3S.CoDeSys.SFCEditor;

internal abstract class Common
{
	public static readonly Guid GUID_EDITUNDO = new Guid("{9ECCAF22-3293-4165-943E-88C2C40B4A58}");

	public static readonly Guid GUID_EDITREDO = new Guid("{871B29A1-9E9F-47f9-A5CE-D56C40976743}");

	public static readonly Guid GUID_EDITCUT = new Guid("{586FB001-60CA-4dd1-A2F9-F9319EE13C95}");

	public static readonly Guid GUID_EDITCOPY = new Guid("{E76B8E0B-9247-41e7-93D5-80FE36AF9449}");

	public static readonly Guid GUID_EDITPASTE = new Guid("{73A7678B-2707-44f6-963B-8A4B3C05A331}");

	public static readonly Guid GUID_EDITDELETE = new Guid("{C5AAECF0-F55A-4864-871E-4584D1CCC9AF}");

	public static readonly Guid GUID_EDITSELECTALL = new Guid("{1C36CA5E-E26D-4edc-9AB7-C7D87690C328}");

	public static readonly Guid GUID_PROPERTYVIEWFACTORY = new Guid("{458169A4-3ABD-4340-AB70-8B75496D76AA}");

	public static readonly Guid GUID_TOOLBOXVIEWFACTORY = new Guid("{1C243B97-28C7-494b-BF6C-4B158342FA86}");

	public static readonly Guid GUID_ATTRIBUTE_NAME = new Guid("{38391C6D-6D4A-42f8-8EE7-9F45E5ADAFA8}");

	public static readonly Guid GUID_ATTRIBUTE_COMMENT = new Guid("{7D894980-AEEA-405c-A0F6-E2B26429C58F}");

	public static readonly Guid GUID_ACTION_OBJECTFACTORY = new Guid("{00393DE5-D8B3-4ff3-845F-37AAB59A22C5}");

	public static readonly Guid GUID_ACTION_DUPLICATION_MODE_PROPERTY = new Guid("{6A58C9AE-B0E2-4127-8D9C-CBFC36A09580}");

	public static readonly Guid GUID_TRANSITION_DUPLICATION_MODE_PROPERTY = new Guid("{B692D244-1E38-4327-8158-14155DCD4996}");

	public static readonly Guid GUID_ATTRIBUTE_INITSTEP = new Guid("{6844A48E-46C2-4cc8-A185-A478F3B99CC0}");

	public static readonly Guid GUID_ATTRIBUTE_PARALLEL = new Guid("{23BDAA98-72EC-41f7-817B-9DEDE5697086}");

	public static readonly Guid GUID_ATTRIBUTE_MINTIME = new Guid("{CACF1A68-236E-47c2-B7B1-1CF9199718CB}");

	public static readonly Guid GUID_ATTRIBUTE_MAXTIME = new Guid("{B693554C-1B01-4a8d-AFDE-9E3A46F7465D}");

	public static readonly Guid GUID_ATTRIBUTE_MAINACTION = new Guid("{700A583F-B4D4-43e4-8C14-629C7CD3BEC8}");

	public static readonly Guid GUID_ATTRIBUTE_ENTRYACTION = new Guid("{A6B08BD8-B696-47e3-9CBF-7408B61C9FF8}");

	public static readonly Guid GUID_ATTRIBUTE_EXITACTION = new Guid("{A2621E18-7DE3-4ea6-AE6D-89E9E0B7BEFD}");

	public static readonly Guid GUID_ATTRIBUTE_DUPLICATION = new Guid("{62E1754B-7629-4E63-9CEC-10AE0C536F1F}");

	public static readonly Guid GUID_ATTRIBUTE_MONITORING = new Guid("{8294DF19-5962-4DEE-A874-1051DABB0E3E}");

	public static readonly string CLIPBOARDDATA_SFCSEGMENT = "SFC-Segment";

	public static readonly string CLIPBOARDDATA_SFCACTIONLIST = "SFC-Actionlist";

	public static readonly string STEP_MAIN_ACTION_SUFFIX = "active";

	public static readonly string STEP_ENTRY_ACTION_SUFFIX = "entry";

	public static readonly string STEP_EXIT_ACTION_SUFFIX = "exit";

	public static readonly string EMB_A = "_a";

	public static readonly string EMB_T = "_t";

	private static readonly Lazy<ICommonHelper> s_commonHelper = new Lazy<ICommonHelper>(() => APEnvironment.CreateCommonHelper());

	internal static bool? s_bUnicodeIdentifiers = null;

	internal static readonly string UNICODE_IDENTIFIERS = "UnicodeIdentifiers";

	internal static readonly string SUB_KEY_COMPILE = "{E709B08B-B6E4-4966-8EED-D793A13114C6}";

	private static ICommonHelper CommonHelper => s_commonHelper.Value;

	public static SFCEditor FocusedSFCEditor => UIHelper.GetFirstFocusedUiElement<SFCEditor>();

	public static SFCViewer FocusedSFCViewer => UIHelper.GetFirstFocusedUiElement<SFCViewer>();

	public static bool IsEditingSFCObject
	{
		get
		{
			IEditorView editorViewInFront = APEnvironment.Engine.Frame.EditorViewInFront;
			if (editorViewInFront != null && APEnvironment.ObjectMgr.ExistsObject(editorViewInFront.Editor.ProjectHandle, editorViewInFront.Editor.ObjectGuid))
			{
				IMetaObjectStub metaObjectStub = APEnvironment.ObjectMgr.GetMetaObjectStub(editorViewInFront.Editor.ProjectHandle, editorViewInFront.Editor.ObjectGuid);
				Debug.Assert(metaObjectStub != null);
				Type[] embeddedObjectTypes = metaObjectStub.EmbeddedObjectTypes;
				if (embeddedObjectTypes != null)
				{
					Type[] array = embeddedObjectTypes;
					foreach (Type c in array)
					{
						if (typeof(ISFCImplementationObject).IsAssignableFrom(c))
						{
							return true;
						}
					}
				}
			}
			return false;
		}
	}

	public static bool UnicodeIdentifiers
	{
		get
		{
			if (s_bUnicodeIdentifiers.HasValue)
			{
				return s_bUnicodeIdentifiers.Value;
			}
			s_bUnicodeIdentifiers = false;
			IProject primaryProject = APEnvironment.Engine.Projects.PrimaryProject;
			IProject2 val = (IProject2)(object)((primaryProject is IProject2) ? primaryProject : null);
			if (val != null)
			{
				IOptionKey val2 = val.GetProjectOptionsRootKey().OpenSubKey(SUB_KEY_COMPILE);
				if (val2 != null && val2.HasValue(UNICODE_IDENTIFIERS, typeof(bool)))
				{
					s_bUnicodeIdentifiers = (bool)val2[UNICODE_IDENTIFIERS];
				}
			}
			return s_bUnicodeIdentifiers.Value;
		}
	}

	public static string GetIdentifier(ISFCAttribute attribute)
	{
		return GetIdentifier(attribute.Value.Value);
	}

	public static string GetIdentifier(string st)
	{
		//IL_0018: Unknown result type (might be due to invalid IL or missing references)
		//IL_001f: Unknown result type (might be due to invalid IL or missing references)
		//IL_0026: Invalid comparison between Unknown and I4
		if (st != null)
		{
			IToken val = null;
			IScanner val2 = ((ILanguageModelManager)APEnvironment.LanguageModelMgr).CreateScanner(st, false, false, false, false);
			val2.GetNext(ref val);
			if ((int)val.Type == 13)
			{
				return val2.GetIdentifier(val);
			}
		}
		return string.Empty;
	}

	public static string GetExpressionText(string stExpression)
	{
		string result = string.Empty;
		if (!string.IsNullOrEmpty(stExpression))
		{
			IScanner val = ((ILanguageModelManager)APEnvironment.LanguageModelMgr).CreateScanner(stExpression, false, false, false, false);
			IParser obj = ((ILanguageModelManager)APEnvironment.LanguageModelMgr).CreateParser(val);
			IParser obj2 = ((obj is IParser2) ? obj : null);
			Debug.Assert(obj2 != null);
			IExpression val2 = ((IParser2)obj2).ParseExpression();
			if (val2 != null)
			{
				result = ((IExprement)val2).ToString();
			}
		}
		return result;
	}

	public static IInputAssistantCategory[] GetInputAssistentCategories(ISFCImplementationObject impl, ISFCItem item)
	{
		//IL_0023: Unknown result type (might be due to invalid IL or missing references)
		if (item.InputAssistantCategories != null)
		{
			return item.InputAssistantCategories;
		}
		ISFCElement element = impl.GetElement(item);
		if (element != null)
		{
			if (element is ISFCElement2)
			{
				return ((ISFCElement2)element).GetInputAssistantCategories(item);
			}
			return ((ISFCItem)element).InputAssistantCategories;
		}
		return null;
	}

	public static Icon GetIcon(IIdentifierInfo iii)
	{
		//IL_000f: Unknown result type (might be due to invalid IL or missing references)
		//IL_0015: Unknown result type (might be due to invalid IL or missing references)
		//IL_0025: Unknown result type (might be due to invalid IL or missing references)
		//IL_002b: Unknown result type (might be due to invalid IL or missing references)
		if (iii == null)
		{
			throw new ArgumentNullException("iii");
		}
		if ((iii.Flags & 1) != 0)
		{
			return GetIcon(iii.Variable);
		}
		if ((iii.Flags & 2) != 0)
		{
			return GetIcon(iii.Signature);
		}
		return null;
	}

	private static Icon GetIcon(ISignature signature)
	{
		if (signature == null)
		{
			return null;
		}
		IPreCompileContext val = default(IPreCompileContext);
		((ILanguageModelManager)APEnvironment.LanguageModelMgr).FindSignature(signature.ObjectGuid, ref val);
		if (val == null)
		{
			return null;
		}
		int num = -1;
		string libraryPath = val.LibraryPath;
		if (libraryPath == null || libraryPath.Length == 0)
		{
			num = APEnvironment.Engine.Projects.PrimaryProject.Handle;
		}
		else
		{
			IProject[] projects = APEnvironment.Engine.Projects.Projects;
			Debug.Assert(projects != null);
			IProject[] array = projects;
			foreach (IProject val2 in array)
			{
				if (string.Compare(val2.Id, libraryPath, StringComparison.OrdinalIgnoreCase) == 0)
				{
					num = val2.Handle;
					break;
				}
			}
		}
		try
		{
			IMetaObjectStub metaObjectStub = APEnvironment.ObjectMgr.GetMetaObjectStub(num, signature.ObjectGuid);
			Debug.Assert(metaObjectStub != null);
			Icon iconForObject = APEnvironment.Engine.Frame.GetIconForObject(metaObjectStub, false);
			if (iconForObject == null)
			{
				iconForObject = APEnvironment.Engine.Frame.GetIconForObject(metaObjectStub, true);
			}
			return iconForObject;
		}
		catch
		{
			return null;
		}
	}

	private static Icon GetIcon(IVariable variable)
	{
		if (variable == null)
		{
			return null;
		}
		if (variable.GetFlag((VarFlag)2))
		{
			return APEnvironment.Engine.ResourceManager.GetIcon(typeof(Common), "_3S.CoDeSys.SFCEditor.Resources.VarInputSmall.ico");
		}
		if (variable.GetFlag((VarFlag)4))
		{
			return APEnvironment.Engine.ResourceManager.GetIcon(typeof(Common), "_3S.CoDeSys.SFCEditor.Resources.VarOutputSmall.ico");
		}
		if (variable.GetFlag((VarFlag)8))
		{
			return APEnvironment.Engine.ResourceManager.GetIcon(typeof(Common), "_3S.CoDeSys.SFCEditor.Resources.VarInOutSmall.ico");
		}
		if (variable.GetFlag((VarFlag)134217728))
		{
			return APEnvironment.Engine.ResourceManager.GetIcon(typeof(Common), "_3S.CoDeSys.SFCEditor.Resources.VarStatSmall.ico");
		}
		if (variable.GetFlag((VarFlag)2097152))
		{
			return APEnvironment.Engine.ResourceManager.GetIcon(typeof(Common), "_3S.CoDeSys.SFCEditor.Resources.VarTempSmall.ico");
		}
		if (variable.GetFlag((VarFlag)128))
		{
			return APEnvironment.Engine.ResourceManager.GetIcon(typeof(Common), "_3S.CoDeSys.SFCEditor.Resources.EnumSmall.ico");
		}
		if (variable.HasAttribute(CompileAttributes.ATTRIBUTE_PROPERTY))
		{
			if (variable.HasAttribute(CompileAttributes.ATTRIBUTE_TRANSITION))
			{
				return APEnvironment.Engine.ResourceManager.GetIcon(typeof(Common), "_3S.CoDeSys.SFCEditor.Resources.TransitionSmall.ico");
			}
			return APEnvironment.Engine.ResourceManager.GetIcon(typeof(Common), "_3S.CoDeSys.SFCEditor.Resources.PropertySmall.ico");
		}
		return APEnvironment.Engine.ResourceManager.GetIcon(typeof(Common), "_3S.CoDeSys.SFCEditor.Resources.VarSmall.ico");
	}

	internal static ISignature[] FindSignaturesByName(int nProjectHandle, Guid callingObjectGuid, string stName, bool bForceLoadLibraries)
	{
		ISignature[] array = ((ILanguageModelManager)APEnvironment.LanguageModelMgr).FindSignaturesByName(nProjectHandle, callingObjectGuid, stName);
		if ((array == null || array.Length == 0) && bForceLoadLibraries)
		{
			ForceLoad();
			array = ((ILanguageModelManager)APEnvironment.LanguageModelMgr).FindSignaturesByName(nProjectHandle, callingObjectGuid, stName);
		}
		return array;
	}

	internal static ISignature FindSignature(Guid guidObject, out IPreCompileContext precom, bool bForceLoadLibraries)
	{
		ISignature val = ((ILanguageModelManager)APEnvironment.LanguageModelMgr).FindSignature(guidObject, ref precom);
		if (val == null && bForceLoadLibraries)
		{
			ForceLoad();
			val = ((ILanguageModelManager)APEnvironment.LanguageModelMgr).FindSignature(guidObject, ref precom);
		}
		return val;
	}

	internal static IVariable2[] LMM4_GetAllVariables(ISignature2 sign, bool bForceLoadLibraries)
	{
		IVariable2[] allVariables = ((ILanguageModelManager4)APEnvironment.LanguageModelMgr).GetAllVariables(sign);
		if ((allVariables == null || allVariables.Length == 0) && bForceLoadLibraries)
		{
			ForceLoad();
			allVariables = ((ILanguageModelManager4)APEnvironment.LanguageModelMgr).GetAllVariables(sign);
		}
		return allVariables;
	}

	private static void ForceLoad()
	{
		APEnvironment.ObjectMgr.FinishLoadProject(APEnvironment.Engine.Projects.PrimaryProject.Handle);
		APEnvironment.LanguageModelMgr.ProcessQueuedLibraryPreCompileContexts(true);
	}

	internal static IMetaObjectStub GetTransitionSubObjectByName(int nProjectHandle, Guid objectGuid, string stName, bool bForceLoadLibraries)
	{
		Guid empty = Guid.Empty;
		IPreCompileContext precom = null;
		ISignature val = FindSignature(objectGuid, out precom, bForceLoadLibraries);
		IIdentifierInfo[] array = null;
		if (val != null)
		{
			array = precom.GetIdentifierInfo(val.ObjectGuid, stName);
		}
		if (array != null && array.Length != 0 && array[0] != null)
		{
			IVariable variable = array[0].Variable;
			ISignature signature = array[0].Signature;
			if (variable != null && signature != null && (variable.HasAttribute("transition") || variable.HasAttribute("property")))
			{
				empty = signature.ObjectGuid;
				if (APEnvironment.ObjectMgr.ExistsObject(nProjectHandle, empty))
				{
					IMetaObjectStub metaObjectStub = APEnvironment.ObjectMgr.GetMetaObjectStub(nProjectHandle, empty);
					if (typeof(IPOUObject).IsAssignableFrom(metaObjectStub.ObjectType))
					{
						Guid[] subObjectGuids = metaObjectStub.SubObjectGuids;
						foreach (Guid guid in subObjectGuids)
						{
							IMetaObjectStub metaObjectStub2 = APEnvironment.ObjectMgr.GetMetaObjectStub(nProjectHandle, guid);
							if (string.Compare(metaObjectStub2.Name, variable.Name, StringComparison.OrdinalIgnoreCase) == 0)
							{
								return metaObjectStub2;
							}
						}
					}
				}
			}
		}
		return null;
	}

	internal static bool CheckInvalidChars(string stIdentifier)
	{
		if (stIdentifier.Contains("\t"))
		{
			return false;
		}
		return true;
	}

	public static void ResetUnicodeIdentifiers()
	{
		s_bUnicodeIdentifiers = null;
	}

	public static string MakeValidIdentifier(string st)
	{
		IPreCompileUtilities preCompileUtils = ((ILanguageModelUtilities)APEnvironment.LanguageModelUtilities).PreCompileUtils;
		IPreCompileUtilities9 val = (IPreCompileUtilities9)(object)((preCompileUtils is IPreCompileUtilities9) ? preCompileUtils : null);
		if (val != null)
		{
			return val.MakeValidIdentifier(st, UnicodeIdentifiers);
		}
		if (st == null)
		{
			return null;
		}
		LStringBuilder lStringBuilder = new LStringBuilder();
		foreach (char c in st)
		{
			if (char.IsLetterOrDigit(c))
			{
				lStringBuilder.Append(c);
			}
			else
			{
				lStringBuilder.Append('_');
			}
		}
		if (lStringBuilder.Length > 0 && char.IsDigit(lStringBuilder[0]))
		{
			lStringBuilder.Insert(0, "_");
		}
		return lStringBuilder.ToString();
	}

	public static IMetaObjectStub GetActionSubObject(int nProjectHandle, Guid objGuid, ISFCAttribute sfcActionAttribute)
	{
		return CommonHelper.GetActionSubObject(nProjectHandle, objGuid, sfcActionAttribute);
	}

	public static IMetaObjectStub GetTransitionSubObject(int nProjectHandle, Guid objGuid, ISFCAttribute sfcTransitionNameAttribute)
	{
		return CommonHelper.GetTransitionSubObject(nProjectHandle, objGuid, sfcTransitionNameAttribute);
	}

	public static bool IsActionObjectEmbedded(IMetaObjectStub mosAction)
	{
		return CommonHelper.IsActionObjectEmbedded(mosAction);
	}

	public static bool IsTransitionObjectEmbedded(IMetaObjectStub mosTransition)
	{
		return CommonHelper.IsTransitionObjectEmbedded(mosTransition);
	}

	public static TransitionMonitoringType MonitoringType(IMetaObjectStub mosTransition)
	{
		//IL_0006: Unknown result type (might be due to invalid IL or missing references)
		return CommonHelper.TransitionMonitoringType(mosTransition);
	}

	public static IMetaObjectStub GetPOUObject(ISFCImplementationObject impl)
	{
		return CommonHelper.GetPOUObject(impl);
	}

	public static IMetaObjectStub GetPOUObject(int nProjectHandle, Guid objGuid)
	{
		return CommonHelper.GetPOUObject(nProjectHandle, objGuid);
	}

	public static IMetaObjectStub GetSubObjectOfPOU(IMetaObjectStub mosPOU, string stChild)
	{
		return CommonHelper.GetSubObjectOfPOU(mosPOU, stChild);
	}

	public static ISFCObjectReference[] FindActionAndTransitionReferences(int nProjectHandle, Guid objGuid, ObjectsCollectorModes collectorMode)
	{
		//IL_0007: Unknown result type (might be due to invalid IL or missing references)
		return CommonHelper.FindActionAndTransitionReferences(nProjectHandle, objGuid, collectorMode).ToArray();
	}
}
