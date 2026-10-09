#define DEBUG
using System;
using System.Diagnostics;
using _3S.CoDeSys.ActionObject;
using _3S.CoDeSys.Core.LanguageModel;
using _3S.CoDeSys.Core.Objects;
using _3S.CoDeSys.ImplementationObject;
using _3S.CoDeSys.POUObject;
using _3S.CoDeSys.ProjectInfoObject;
using _3S.CoDeSys.ProjectLocalization;
using _3S.CoDeSys.PropertyObject;
using _3S.CoDeSys.TransitionObject;
using _3S.CoDeSys.Utilities;

namespace _3S.CoDeSys.SFCObject;

internal abstract class Common
{
	public static readonly Guid GUID_ATTRIBUTE_COMMENT = new Guid("{7D894980-AEEA-405c-A0F6-E2B26429C58F}");

	public static readonly Guid GUID_ACTION_DUPLICATION_MODE_PROPERTY = new Guid("{6A58C9AE-B0E2-4127-8D9C-CBFC36A09580}");

	public static readonly Guid GUID_TRANSITION_DUPLICATION_MODE_PROPERTY = new Guid("{B692D244-1E38-4327-8158-14155DCD4996}");

	public static readonly Guid GUID_TRANSITION_MONITORING_PROPERTY = new Guid("{15B32D66-2B98-4CDD-9006-3C5FA5520AA8}");

	private static readonly Lazy<ILocalizationHelper> s_translationHelper = new Lazy<ILocalizationHelper>(() => APEnvironment.LocalizationManagerOrNull.Helper);

	internal static ILocalizationHelper TranslationHelper => s_translationHelper.Value;

	public static bool UseSimpleLibraryHandling
	{
		get
		{
			bool flag = false;
			if (APEnvironment.Engine.OEMCustomization.HasValue("SFC", "IecSfcUsePouLibrary"))
			{
				flag = APEnvironment.Engine.OEMCustomization.GetBoolValue("SFC", "IecSfcUsePouLibrary");
			}
			if (APEnvironment.CompilerVersionMgr.CompilerVersionGreaterEq((ushort)3, (ushort)4, (ushort)4, (ushort)0) && !flag)
			{
				return true;
			}
			return false;
		}
	}

	public static bool UseAnalyzationFeature
	{
		get
		{
			bool flag = false;
			if (APEnvironment.Engine.OEMCustomization.HasValue("SFC", "AnalyzationLibraryDisabled"))
			{
				flag = APEnvironment.Engine.OEMCustomization.GetBoolValue("SFC", "AnalyzationLibraryDisabled");
			}
			if (APEnvironment.CompilerVersionMgr.CompilerVersionGreaterEq((ushort)3, (ushort)5, (ushort)2, (ushort)0) && !flag)
			{
				return true;
			}
			return false;
		}
	}

	internal static IMetaObjectStub GetActionSubObject(int nProjectHandle, Guid objGuid, ISFCAttribute sfcActionAttribute)
	{
		string identifier = GetIdentifier(sfcActionAttribute);
		if (identifier.Length > 0)
		{
			IMetaObjectStub pOUObject = GetPOUObject(nProjectHandle, objGuid);
			if (pOUObject != null)
			{
				IMetaObjectStub subObjectOfPOU = GetSubObjectOfPOU(pOUObject, identifier);
				if (subObjectOfPOU != null && typeof(IActionObject).IsAssignableFrom(subObjectOfPOU.ObjectType))
				{
					return subObjectOfPOU;
				}
			}
		}
		return null;
	}

	internal static IMetaObjectStub GetTransitionSubObject(int nProjectHandle, Guid objGuid, ISFCAttribute sfcTransitionNameAttribute)
	{
		string identifier = GetIdentifier(sfcTransitionNameAttribute);
		if (identifier.Length > 0)
		{
			IMetaObjectStub pOUObject = GetPOUObject(nProjectHandle, objGuid);
			if (pOUObject != null)
			{
				IMetaObjectStub subObjectOfPOU = GetSubObjectOfPOU(pOUObject, identifier);
				if (subObjectOfPOU != null && typeof(ITransitionObject).IsAssignableFrom(subObjectOfPOU.ObjectType))
				{
					return subObjectOfPOU;
				}
			}
		}
		return null;
	}

	internal static bool IsActionObjectEmbedded(IMetaObjectStub mosAction)
	{
		Debug.Assert(mosAction != null);
		Debug.Assert(typeof(IActionObject).IsAssignableFrom(mosAction.ObjectType));
		IObjectProperty property = mosAction.GetProperty(GUID_ACTION_DUPLICATION_MODE_PROPERTY);
		IActionObjectDuplicationModeProperty val = (IActionObjectDuplicationModeProperty)(object)((property is IActionObjectDuplicationModeProperty) ? property : null);
		if (val != null)
		{
			return val.Deep;
		}
		return false;
	}

	internal static bool IsTransitionObjectEmbedded(IMetaObjectStub mosTransition)
	{
		Debug.Assert(mosTransition != null);
		Debug.Assert(typeof(ITransitionObject).IsAssignableFrom(mosTransition.ObjectType) || typeof(IPropertyObject).IsAssignableFrom(mosTransition.ObjectType));
		IObjectProperty property = mosTransition.GetProperty(GUID_TRANSITION_DUPLICATION_MODE_PROPERTY);
		ITransitionObjectDuplicationModeProperty val = (ITransitionObjectDuplicationModeProperty)(object)((property is ITransitionObjectDuplicationModeProperty) ? property : null);
		if (val != null)
		{
			return val.Deep;
		}
		return false;
	}

	internal static TransitionMonitoringType TransitionMonitoringType(IMetaObjectStub mosTransition)
	{
		Debug.Assert(mosTransition != null);
		Debug.Assert(typeof(ITransitionObject).IsAssignableFrom(mosTransition.ObjectType) || typeof(IPropertyObject).IsAssignableFrom(mosTransition.ObjectType));
		IObjectProperty property = mosTransition.GetProperty(GUID_TRANSITION_MONITORING_PROPERTY);
		ITransitionMonitoringProperty val = (ITransitionMonitoringProperty)(object)((property is ITransitionMonitoringProperty) ? property : null);
		if (val != null && val.EnableMonitoring)
		{
			if (!val.MonitoringByCall)
			{
				return (TransitionMonitoringType)1;
			}
			return (TransitionMonitoringType)2;
		}
		return (TransitionMonitoringType)0;
	}

	internal static IMetaObjectStub GetPOUObject(ISFCImplementationObject impl)
	{
		IObject ownerObject = ((IEmbeddedObject)impl).OwnerObject;
		return GetPOUObject(ownerObject.MetaObject.ProjectHandle, ownerObject.MetaObject.ObjectGuid);
	}

	internal static IMetaObjectStub GetPOUObject(int nProjectHandle, Guid objGuid)
	{
		while (objGuid != Guid.Empty)
		{
			IMetaObjectStub metaObjectStub = APEnvironment.ObjectMgr.GetMetaObjectStub(nProjectHandle, objGuid);
			if (typeof(IPOUObject).IsAssignableFrom(metaObjectStub.ObjectType))
			{
				return metaObjectStub;
			}
			objGuid = metaObjectStub.ParentObjectGuid;
		}
		return null;
	}

	internal static IMetaObjectStub GetSubObjectOfPOU(IMetaObjectStub mosPOU, string stChild)
	{
		Debug.Assert(typeof(IPOUObject).IsAssignableFrom(mosPOU.ObjectType));
		int projectHandle = mosPOU.ProjectHandle;
		Guid[] subObjectGuids = mosPOU.SubObjectGuids;
		foreach (Guid guid in subObjectGuids)
		{
			IMetaObjectStub metaObjectStub = APEnvironment.ObjectMgr.GetMetaObjectStub(projectHandle, guid);
			if (string.Compare(metaObjectStub.Name, stChild, StringComparison.OrdinalIgnoreCase) == 0)
			{
				return metaObjectStub;
			}
		}
		return null;
	}

	internal static LList<ISFCObjectReference> FindActionAndTransitionReferences(int nProjectHandle, Guid objGuid, ObjectsCollectorModes collectorMode)
	{
		//IL_008d: Unknown result type (might be due to invalid IL or missing references)
		//IL_017b: Unknown result type (might be due to invalid IL or missing references)
		IMetaObjectStub pOUObject = GetPOUObject(nProjectHandle, objGuid);
		LList<ISFCObjectReference> lList = new LList<ISFCObjectReference>();
		if (pOUObject != null)
		{
			Type[] embeddedObjectTypes = pOUObject.EmbeddedObjectTypes;
			if (embeddedObjectTypes != null && embeddedObjectTypes.Length == 2 && typeof(ISFCImplementationObject).IsAssignableFrom(embeddedObjectTypes[1]))
			{
				IObject @object = APEnvironment.ObjectMgr.GetObjectToRead(pOUObject.ProjectHandle, pOUObject.ObjectGuid).Object;
				IObject obj = ((@object is IPOUObject) ? @object : null);
				Debug.Assert(obj != null);
				IImplementationObject implementation = ((IPOUObject)obj).Implementation;
				IImplementationObject obj2 = ((implementation is ISFCImplementationObject) ? implementation : null);
				Debug.Assert(obj2 != null);
				SFCEmbeddedObjectsReferenceCollector sFCEmbeddedObjectsReferenceCollector = new SFCEmbeddedObjectsReferenceCollector();
				sFCEmbeddedObjectsReferenceCollector.Initialize(pOUObject.ProjectHandle, pOUObject.ObjectGuid, collectorMode, bEmbeddedOnly: false);
				((ISFCElement)((ISFCImplementationObject)obj2).Root).Accept((ISFCElementVisitor)(object)sFCEmbeddedObjectsReferenceCollector);
				lList.AddRange(sFCEmbeddedObjectsReferenceCollector.References);
			}
			Guid[] subObjectGuids = pOUObject.SubObjectGuids;
			foreach (Guid guid in subObjectGuids)
			{
				IMetaObjectStub metaObjectStub = APEnvironment.ObjectMgr.GetMetaObjectStub(pOUObject.ProjectHandle, guid);
				if (metaObjectStub != null && typeof(IActionObject).IsAssignableFrom(metaObjectStub.ObjectType))
				{
					Type[] embeddedObjectTypes2 = metaObjectStub.EmbeddedObjectTypes;
					if (embeddedObjectTypes2 != null && embeddedObjectTypes2.Length == 1 && typeof(ISFCImplementationObject).IsAssignableFrom(embeddedObjectTypes2[0]))
					{
						IObject object2 = APEnvironment.ObjectMgr.GetObjectToRead(metaObjectStub.ProjectHandle, guid).Object;
						IObject obj3 = ((object2 is IActionObject) ? object2 : null);
						Debug.Assert(obj3 != null);
						IImplementationObject implementation2 = ((IActionObject)obj3).Implementation;
						IImplementationObject obj4 = ((implementation2 is ISFCImplementationObject) ? implementation2 : null);
						Debug.Assert(obj4 != null);
						SFCEmbeddedObjectsReferenceCollector sFCEmbeddedObjectsReferenceCollector2 = new SFCEmbeddedObjectsReferenceCollector();
						sFCEmbeddedObjectsReferenceCollector2.Initialize(metaObjectStub.ProjectHandle, metaObjectStub.ObjectGuid, collectorMode, bEmbeddedOnly: false);
						((ISFCElement)((ISFCImplementationObject)obj4).Root).Accept((ISFCElementVisitor)(object)sFCEmbeddedObjectsReferenceCollector2);
						lList.AddRange(sFCEmbeddedObjectsReferenceCollector2.References);
					}
				}
			}
		}
		return lList;
	}

	public static string GetWarningPragma(string idWarning, long idItem, params object[] parameters)
	{
		return $"{GetPositionPragma(idItem)}{GetWarningPragma(idWarning, parameters)}";
	}

	public static string GetWarningPragma(string idWarning, params object[] parameters)
	{
		if (idWarning == null)
		{
			throw new ArgumentNullException("idWarning");
		}
		return GetWarningPragma(string.Format(Strings.GetString(idWarning), parameters));
	}

	public static string GetWarningPragma(string stWarning)
	{
		return InternalWarningPragma(stWarning, bCompileOnly: false);
	}

	public static string GetCompileWarningPragma(string idWarning, long idItem, params object[] parameters)
	{
		return $"{GetPositionPragma(idItem)}{GetCompileWarningPragma(idWarning, parameters)}";
	}

	public static string GetCompileWarningPragma(string idWarning, params object[] parameters)
	{
		if (idWarning == null)
		{
			throw new ArgumentNullException("idWarning");
		}
		return GetCompileWarningPragma(string.Format(Strings.GetString(idWarning), parameters));
	}

	public static string GetCompileWarningPragma(string stWarning)
	{
		return InternalWarningPragma(stWarning, bCompileOnly: true);
	}

	private static string InternalWarningPragma(string stWarning, bool bCompileOnly)
	{
		if (stWarning == null)
		{
			throw new ArgumentNullException("stWarning");
		}
		LStringBuilder lStringBuilder = new LStringBuilder(stWarning.Length);
		foreach (char c in stWarning)
		{
			if (c == '\'')
			{
				lStringBuilder.Append("$'");
			}
			else
			{
				lStringBuilder.Append(c);
			}
		}
		if (bCompileOnly)
		{
			return "{warning '" + lStringBuilder.ToString() + "' show_compile}\r\n";
		}
		return "{warning '" + lStringBuilder.ToString() + "'}\r\n";
	}

	public static string GetErrorPragma(string idError, long idItem, params string[] parameters)
	{
		return $"{GetPositionPragma(idItem)}{GetErrorPragma(idError, parameters)}";
	}

	public static string GetErrorPragma(string idError, params string[] parameters)
	{
		if (idError == null)
		{
			throw new ArgumentNullException("idError");
		}
		return GetErrorPragma(string.Format(Strings.GetString(idError), parameters));
	}

	public static string GetErrorPragma(string stError)
	{
		return InternalErrorPragma(stError, bCompileOnly: false);
	}

	public static string GetCompileErrorPragma(string idError, long idItem, params string[] parameters)
	{
		return $"{GetPositionPragma(idItem)}{GetCompileErrorPragma(idError, parameters)}";
	}

	public static string GetCompileErrorPragma(string idError, params string[] parameters)
	{
		if (idError == null)
		{
			throw new ArgumentNullException("idError");
		}
		return GetCompileErrorPragma(string.Format(Strings.GetString(idError), parameters));
	}

	public static string GetCompileErrorPragma(string stError)
	{
		return InternalErrorPragma(stError, bCompileOnly: true);
	}

	private static string InternalErrorPragma(string stError, bool bCompileOnly)
	{
		if (stError == null)
		{
			throw new ArgumentNullException("stError");
		}
		LStringBuilder lStringBuilder = new LStringBuilder(stError.Length);
		foreach (char c in stError)
		{
			if (c == '\'')
			{
				lStringBuilder.Append("$'");
			}
			else
			{
				lStringBuilder.Append(c);
			}
		}
		if (bCompileOnly)
		{
			return "{error '" + lStringBuilder.ToString() + "' show_compile}\r\n";
		}
		return "{error '" + lStringBuilder.ToString() + "'}\r\n";
	}

	public static string GetPositionPragma(long id)
	{
		return "{p " + id + "}";
	}

	public static bool IsStepElement(ISFCElement element)
	{
		//IL_0055: Unknown result type (might be due to invalid IL or missing references)
		Debug.Assert(element != null);
		if (element is ISFCStep || element is ISFCJump)
		{
			return true;
		}
		if (element is ISFCMacro)
		{
			ISFCMacro val = (ISFCMacro)(object)((element is ISFCMacro) ? element : null);
			if (val.GetSegment().ElementCount > 0)
			{
				return IsStepElement((ISFCElement)(object)val.GetSegment().GetElement(0));
			}
			return true;
		}
		if (element is ISFCBranch)
		{
			return ((ISFCBranch)element).Parallel;
		}
		return false;
	}

	public static bool IsTransitionElement(ISFCElement element)
	{
		//IL_004d: Unknown result type (might be due to invalid IL or missing references)
		Debug.Assert(element != null);
		if (element is ISFCTransition)
		{
			return true;
		}
		if (element is ISFCMacro)
		{
			ISFCMacro val = (ISFCMacro)(object)((element is ISFCMacro) ? element : null);
			if (val.GetSegment().ElementCount > 0)
			{
				return IsTransitionElement((ISFCElement)(object)val.GetSegment().GetElement(0));
			}
			return true;
		}
		if (element is ISFCBranch)
		{
			return !((ISFCBranch)element).Parallel;
		}
		return false;
	}

	public static string EncodeIdentifier(ISFCAttribute attribute)
	{
		return EncodeIdentifier(attribute.Value.Value);
	}

	public static string EncodeIdentifier(string st)
	{
		//IL_0039: Unknown result type (might be due to invalid IL or missing references)
		//IL_0046: Unknown result type (might be due to invalid IL or missing references)
		//IL_004d: Invalid comparison between Unknown and I4
		//IL_00df: Unknown result type (might be due to invalid IL or missing references)
		//IL_00e6: Invalid comparison between Unknown and I4
		//IL_008e: Unknown result type (might be due to invalid IL or missing references)
		//IL_0093: Unknown result type (might be due to invalid IL or missing references)
		//IL_0095: Unknown result type (might be due to invalid IL or missing references)
		//IL_0099: Unknown result type (might be due to invalid IL or missing references)
		//IL_00ab: Expected I4, but got Unknown
		if (st != null)
		{
			string text = "";
			IScanner val = ((ILanguageModelManager21)APEnvironment.LanguageModelMgr).CreateScanner(st, false, false, false, false);
			IParser obj = ((ILanguageModelManager21)APEnvironment.LanguageModelMgr).CreateParser(val);
			Debug.Assert(obj != null);
			IExpression val2 = obj.ParseOperand();
			IToken val3 = default(IToken);
			val.GetNext(ref val3);
			if (val2 != null && (int)val3.Type == 21 && (val2 is IVariableExpression || val2 is ICompoAccessExpression || val2 is ICallExpression || val2 is IIndexAccessExpression || val2 is IGlobalScopeExpression))
			{
				IScanner val4 = ((ILanguageModelManager21)APEnvironment.LanguageModelMgr).CreateScanner(st, false, false, false, false);
				while ((int)val4.GetNext(ref val3) != 21)
				{
					TokenType type = val3.Type;
					switch (type - 13)
					{
					case 0:
						text += val4.GetIdentifier(val3);
						break;
					case 2:
						text += "_";
						break;
					case 1:
						text += EncodeInteger(val4, val3);
						break;
					}
				}
				return text;
			}
		}
		return string.Empty;
	}

	public static string EncodeInteger(IScanner scanner, IToken token)
	{
		//IL_0012: Unknown result type (might be due to invalid IL or missing references)
		//IL_0019: Invalid comparison between Unknown and I4
		if (APEnvironment.CompilerVersionMgr.CompilerVersionGreaterEq((ushort)3, (ushort)5, (ushort)7, (ushort)20) && (int)token.Type == 14)
		{
			ulong num = default(ulong);
			bool flag = default(bool);
			Operator val = default(Operator);
			bool flag2 = default(bool);
			scanner.GetInteger(token, ref num, ref flag, ref val, ref flag2);
			return string.Format("{0}{1}", flag ? "m" : "", num);
		}
		return string.Empty;
	}

	public static string GetIdentifier(ISFCAttribute attribute)
	{
		return GetIdentifier(attribute.Value.Value);
	}

	public static string GetIdentifier(string st)
	{
		if (!string.IsNullOrEmpty(st))
		{
			IScanner val = ((ILanguageModelManager21)APEnvironment.LanguageModelMgr).CreateScanner(st, false, false, false, false);
			val.AllowMultipleUnderlines = true;
			IParser obj = ((ILanguageModelManager21)APEnvironment.LanguageModelMgr).CreateParser(val);
			Debug.Assert(obj != null);
			IExpression val2 = obj.ParseOperand();
			if (val2 == null)
			{
				return string.Empty;
			}
			return ((IExprement)val2).ToString();
		}
		return string.Empty;
	}

	public static string GetToken(ISFCAttribute attribute)
	{
		return GetToken(attribute.Value.Value);
	}

	public static string GetToken(string st)
	{
		//IL_0017: Unknown result type (might be due to invalid IL or missing references)
		if (st != null)
		{
			IToken val = null;
			IScanner obj = ((ILanguageModelManager21)APEnvironment.LanguageModelMgr).CreateScanner(st, false, false, false, false);
			obj.GetNext(ref val);
			return obj.GetTokenText(val);
		}
		return string.Empty;
	}

	public static string GetExpressionText(string stExpression)
	{
		string result = string.Empty;
		if (!string.IsNullOrEmpty(stExpression))
		{
			IScanner val = ((ILanguageModelManager21)APEnvironment.LanguageModelMgr).CreateScanner(stExpression, false, false, false, false);
			IParser obj = ((ILanguageModelManager21)APEnvironment.LanguageModelMgr).CreateParser(val);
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

	public static IVersion StringToVersion(string stValue)
	{
		IVersion obj = APEnvironment.CreateVersionImpl();
		Debug.Assert(obj != null);
		obj.FromString(stValue);
		return obj;
	}

	public static string BuildIECString(string st)
	{
		LStringBuilder lStringBuilder = new LStringBuilder();
		lStringBuilder.Append("'");
		foreach (char c in st)
		{
			switch (c)
			{
			case '\t':
				lStringBuilder.Append("$T");
				continue;
			case '\f':
				lStringBuilder.Append("$P");
				continue;
			case '\n':
				lStringBuilder.Append("$N");
				continue;
			case '\r':
				lStringBuilder.Append("$R");
				continue;
			case '\'':
				lStringBuilder.Append("$'");
				continue;
			case '$':
				lStringBuilder.Append("$$");
				continue;
			}
			if (c < ' ' && c >= '\0')
			{
				lStringBuilder.AppendFormat("${0:2X}", c);
			}
			else
			{
				lStringBuilder.Append(c);
			}
		}
		lStringBuilder.Append("'");
		return lStringBuilder.ToString();
	}

	internal static string EscapeIdentifier(string stOrigin)
	{
		return stOrigin.Replace("$", "$$");
	}
}
