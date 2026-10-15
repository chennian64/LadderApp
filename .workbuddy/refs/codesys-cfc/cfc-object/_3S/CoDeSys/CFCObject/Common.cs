#define DEBUG
using System;
using System.Collections;
using System.Collections.Generic;
using System.Diagnostics;
using System.Linq;
using _3S.CoDeSys.ActionObject;
using _3S.CoDeSys.ApplicationObject;
using _3S.CoDeSys.Core.LanguageModel;
using _3S.CoDeSys.Core.Objects;
using _3S.CoDeSys.DeviceObject;
using _3S.CoDeSys.LanguageModelUtilities;
using _3S.CoDeSys.MethodObject;
using _3S.CoDeSys.POUObject;
using _3S.CoDeSys.ProjectLocalization;
using _3S.CoDeSys.PropertyObject;
using _3S.CoDeSys.Utilities;

namespace _3S.CoDeSys.CFCObject;

internal abstract class Common
{
	public static readonly Guid GUID_CATEGORY_STANDARDDATATYPES = new Guid("{6922267C-ED90-4ab7-B273-8DA493EA6541}");

	public static readonly Guid GUID_METHODOBJECT = new Guid("{F8A58466-D7F6-439f-BBB8-D4600E41D099}");

	public static readonly Version V3_2_1_20 = new Version(3, 2, 1, 20);

	public static readonly Version V3_3_0_0 = new Version(3, 3, 0, 0);

	public static readonly Version V3_3_1_0 = new Version(3, 3, 1, 0);

	public static readonly Version V3_4_1_0 = new Version(3, 4, 1, 0);

	public static readonly Version V3_4_3_0 = new Version(3, 4, 3, 0);

	public static readonly Version V3_5_1_0 = new Version(3, 5, 1, 0);

	public static readonly Version V3_5_3_0 = new Version(3, 5, 3, 0);

	public static readonly Version V3_5_2_0 = new Version(3, 5, 2, 0);

	public static readonly Version V3_5_3_50 = new Version(3, 5, 3, 50);

	public static readonly Version V3_5_3_80 = new Version(3, 5, 3, 80);

	public static readonly Version V3_5_4_0 = new Version(3, 5, 4, 0);

	public static readonly Version V3_5_5_0 = new Version(3, 5, 5, 0);

	public static readonly string ST_PARAMETERMETHODNAME = "__InitializeParameters_{0}";

	public static readonly string ST_PARAMETERMETHODRETURNTYPE = "BOOL";

	public static readonly string ST_PARAMETERVARIABLE = "__bInitParameters_{0}";

	private static readonly Lazy<IPreCompileUtilities7> s_precompileUtilities7 = new Lazy<IPreCompileUtilities7>(() => (IPreCompileUtilities7)APEnvironment.LanguageModelUtilities.PreCompileUtils);

	private static readonly Lazy<ILocalizationHelper> s_translationHelper = new Lazy<ILocalizationHelper>(() => APEnvironment.LocalizationManagerOrNull.Helper);

	internal static IPreCompileUtilities7 PreCompileUtilities7 => s_precompileUtilities7.Value;

	internal static ILocalizationHelper TranslationHelper => s_translationHelper.Value;

	public static bool AvoidImprovedParameterInitialization(IObject obj)
	{
		if (typeof(IPOUMethodObject).IsAssignableFrom(((object)obj).GetType()) || typeof(IPropertyAccessorObject).IsAssignableFrom(((object)obj).GetType()) || IsFunction(obj))
		{
			return true;
		}
		return false;
	}

	internal static Guid GetApplicationGuid(int projectHandle, Guid objectGuid)
	{
		Guid result = Guid.Empty;
		Guid guid = objectGuid;
		while (guid != Guid.Empty)
		{
			IMetaObjectStub metaObjectStub = ((IObjectManager)APEnvironment.ObjectMgr).GetMetaObjectStub(projectHandle, guid);
			Debug.Assert(metaObjectStub != null);
			if (typeof(IApplicationObject).IsAssignableFrom(metaObjectStub.ObjectType))
			{
				result = guid;
				break;
			}
			guid = metaObjectStub.ParentObjectGuid;
		}
		return result;
	}

	private static bool IsFunction(IObject obj)
	{
		//IL_003e: Unknown result type (might be due to invalid IL or missing references)
		//IL_005a: Unknown result type (might be due to invalid IL or missing references)
		//IL_0061: Invalid comparison between Unknown and I4
		//IL_0043: Unknown result type (might be due to invalid IL or missing references)
		//IL_004a: Invalid comparison between Unknown and I4
		//IL_0063: Unknown result type (might be due to invalid IL or missing references)
		//IL_0067: Invalid comparison between Unknown and I4
		//IL_004e: Unknown result type (might be due to invalid IL or missing references)
		//IL_0053: Unknown result type (might be due to invalid IL or missing references)
		Debug.Assert(obj != null);
		IPOUObject val = (IPOUObject)(object)((obj is IPOUObject) ? obj : null);
		if (val == null)
		{
			return false;
		}
		string declarationSnippet = ((ILanguageModelSnippetProvider)val.Interface).GetDeclarationSnippet();
		if (declarationSnippet != null)
		{
			IScanner val2 = ((ILanguageModelManager)APEnvironment.LanguageModelMgr).CreateScanner(declarationSnippet, false, false, false, false);
			Debug.Assert(val2 != null);
			Operator val3 = (Operator)0;
			IToken val4 = default(IToken);
			while ((int)val2.GetNext(ref val4) != 21)
			{
				if ((int)val4.Type == 15)
				{
					val3 = val2.GetOperator(val4);
					break;
				}
			}
			if ((int)val3 == 87)
			{
				return true;
			}
			return false;
		}
		return false;
	}

	internal static void GetDeviceApplicationGuids(int projectHandle, Guid objectGuid, out Guid deviceGuid, out Guid applicationGuid)
	{
		applicationGuid = Guid.Empty;
		deviceGuid = Guid.Empty;
		Guid guid = objectGuid;
		while (guid != Guid.Empty)
		{
			IMetaObjectStub metaObjectStub = ((IObjectManager)APEnvironment.ObjectMgr).GetMetaObjectStub(projectHandle, guid);
			Debug.Assert(metaObjectStub != null);
			if (typeof(IApplicationObject).IsAssignableFrom(metaObjectStub.ObjectType))
			{
				applicationGuid = guid;
			}
			if (typeof(IDeviceObject).IsAssignableFrom(metaObjectStub.ObjectType))
			{
				deviceGuid = guid;
				break;
			}
			guid = metaObjectStub.ParentObjectGuid;
		}
	}

	public static string GetImplicitVariable(IObject owner, long lImpVar, bool bDecl)
	{
		string text = null;
		text = ((!APEnvironment.CompilerVersionMgr.CompilerVersionGreaterEq((ushort)3, (ushort)5, (ushort)11, (ushort)0)) ? GetActionName(owner) : owner.MetaObject.Name);
		text = ((text == null) ? string.Empty : (text + "__"));
		if (APEnvironment.CompilerVersionMgr.CompilerVersionGreaterEq((ushort)3, (ushort)3, (ushort)0, (ushort)0))
		{
			return $"{text}ImpVar__{lImpVar}";
		}
		if (bDecl)
		{
			return $"{text}ImpVar_{lImpVar}";
		}
		return $"{{implicit on}}{text}ImpVar_{lImpVar}{{implicit off}}";
	}

	public static bool IsShortCircuitOperator(OperatorInfo op)
	{
		if (op == null)
		{
			return false;
		}
		if (op.Name == "AND_THEN" || op.Name == "OR_ELSE")
		{
			return true;
		}
		return false;
	}

	public static string GetActionName(IObject owner)
	{
		if (typeof(IActionObject).IsAssignableFrom(((object)owner).GetType()))
		{
			return owner.MetaObject.Name;
		}
		return null;
	}

	internal static IList<ICFCConnection> GetAssociatedConnections(ICFCImplementationObject implObj, ICFCElement element)
	{
		if (implObj == null)
		{
			throw new ArgumentNullException("implObj");
		}
		if (element == null)
		{
			throw new ArgumentNullException("element");
		}
		LList<ICFCConnection> lList = new LList<ICFCConnection>();
		((IEnumerable)implObj.Items).OfType<ICFCConnection>().ToArray();
		foreach (ICFCConnection item in ((IEnumerable)implObj.Items).OfType<ICFCConnection>())
		{
			ICFCConnection val = ((item is ICFCConnection) ? item : null);
			if (val != null && ((val.SourcePin != null && ((ICFCItem)val.SourcePin).OwningList == element.Outputs) || (val.SourcePin != null && ((ICFCItem)val.SourcePin).OwningList == element.Inputs) || (val.DestinationPin != null && ((ICFCItem)val.DestinationPin).OwningList == element.Outputs) || (val.DestinationPin != null && ((ICFCItem)val.DestinationPin).OwningList == element.Inputs)))
			{
				lList.Add(val);
			}
		}
		return lList;
	}

	internal static bool IsInputOrOutputText(ICFCElement element, ICFCText text)
	{
		if (element == null)
		{
			return false;
		}
		for (int i = 0; i < element.Inputs.Count; i++)
		{
			if (element.Texts[i] == text)
			{
				return true;
			}
		}
		for (int j = element.Inputs.Count; j < element.Inputs.Count + element.Outputs.Count; j++)
		{
			if (element.Texts[j] == text)
			{
				return true;
			}
		}
		return false;
	}

	internal static bool IsInstanceText(ICFCText text)
	{
		if (text == null)
		{
			return false;
		}
		if (((ICFCItem)text).OwningList != null && ((ICFCItem)text).OwningList.Owner != null)
		{
			if (((ICFCItem)text).OwningList.Owner is CFCBoxElement cFCBoxElement)
			{
				if (cFCBoxElement.Texts[cFCBoxElement.Inputs.Count + cFCBoxElement.Outputs.Count + 1] == text)
				{
					return true;
				}
				return false;
			}
			return false;
		}
		return false;
	}

	internal static bool IsTypeText(ICFCText text)
	{
		if (text == null)
		{
			return false;
		}
		if (((ICFCItem)text).OwningList != null && ((ICFCItem)text).OwningList.Owner != null)
		{
			object owner = ((ICFCItem)text).OwningList.Owner;
			ICFCElement val = (ICFCElement)((owner is ICFCElement) ? owner : null);
			if (val != null)
			{
				if (val is CFCBoxElement && val.Texts[val.Inputs.Count + val.Outputs.Count] == text)
				{
					return true;
				}
				if (val is CFCComposerElement && val.Texts[val.Inputs.Count] == text)
				{
					return true;
				}
				if (val is CFCSelectorElement && val.Texts[0] == text)
				{
					return true;
				}
				return false;
			}
			return false;
		}
		return false;
	}

	internal static bool IsInputOrOutputText(ICFCText text)
	{
		if (text == null)
		{
			return false;
		}
		if (((ICFCItem)text).OwningList != null && ((ICFCItem)text).OwningList.Owner != null)
		{
			object owner = ((ICFCItem)text).OwningList.Owner;
			ICFCElement val = (ICFCElement)((owner is ICFCElement) ? owner : null);
			if (val != null)
			{
				int num = val.Texts.IndexOf((ICFCItem)(object)text);
				if (val is CFCBoxElement && num > -1 && num < val.Inputs.Count + val.Outputs.Count)
				{
					return true;
				}
				if (val is CFCComposerElement && num > -1 && num < val.Inputs.Count)
				{
					return true;
				}
				if (val is CFCSelectorElement && num > -1 && num > 0)
				{
					return true;
				}
				if (num == 0 && (val is CFCInputElement || val is CFCOutputElement || val is CFCSinkConnectionMark || val is CFCSourceConnectionMark || val is CFCJumpElement || val is CFCReturnElement || val is CFCLabelElement))
				{
					return true;
				}
				return false;
			}
			return false;
		}
		return false;
	}
}
