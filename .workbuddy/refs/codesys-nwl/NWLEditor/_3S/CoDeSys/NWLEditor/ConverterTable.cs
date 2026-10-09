using System;
using _3S.CoDeSys.Core.LanguageModel;
using _3S.CoDeSys.Core.Online;
using _3S.CoDeSys.Utilities;

namespace _3S.CoDeSys.NWLEditor;

public class ConverterTable
{
	private static ConverterTable _instance = null;

	private LDictionary<IOnlineVarRef, DisplayMode> _onlineVarRefToDisplayMode = new LDictionary<IOnlineVarRef, DisplayMode>();

	private LDictionary<IOnlineVarRef, object> _onlineVarRefsWithoutPragma = new LDictionary<IOnlineVarRef, object>();

	private static readonly IConverterToIEC s_binaryConverter = ((ILanguageModelManager21)APEnvironment.LanguageModelMgr).GetConverterToIEC(true, true, (DisplayMode)0);

	private static readonly IConverterToIEC s_decimalConverter = ((ILanguageModelManager21)APEnvironment.LanguageModelMgr).GetConverterToIEC(true, true, (DisplayMode)1);

	private static readonly IConverterToIEC s_hexadecimalConverter = ((ILanguageModelManager21)APEnvironment.LanguageModelMgr).GetConverterToIEC(true, true, (DisplayMode)2);

	public static ConverterTable Singleton
	{
		get
		{
			if (_instance == null)
			{
				_instance = new ConverterTable();
			}
			return _instance;
		}
	}

	internal DisplayMode GetDisplayMode(IOnlineVarRef varRef, Guid onlineApplication)
	{
		//IL_000f: Unknown result type (might be due to invalid IL or missing references)
		//IL_0025: Unknown result type (might be due to invalid IL or missing references)
		//IL_0062: Unknown result type (might be due to invalid IL or missing references)
		//IL_0042: Unknown result type (might be due to invalid IL or missing references)
		//IL_004e: Unknown result type (might be due to invalid IL or missing references)
		if (_onlineVarRefsWithoutPragma.ContainsKey(varRef))
		{
			return GetGlobalDisplayMode();
		}
		if (_onlineVarRefToDisplayMode.TryGetValue(varRef, out var value))
		{
			return value;
		}
		DisplayMode? displayModeFromPragma = GetDisplayModeFromPragma(varRef, onlineApplication);
		if (displayModeFromPragma.HasValue)
		{
			_onlineVarRefToDisplayMode[varRef] = displayModeFromPragma.Value;
			return displayModeFromPragma.Value;
		}
		_onlineVarRefsWithoutPragma[varRef] = null;
		return GetGlobalDisplayMode();
	}

	internal IConverterToIEC GetConverter(IOnlineVarRef varRef, Guid onlineApplication)
	{
		//IL_0003: Unknown result type (might be due to invalid IL or missing references)
		//IL_0008: Unknown result type (might be due to invalid IL or missing references)
		//IL_0009: Unknown result type (might be due to invalid IL or missing references)
		//IL_001b: Expected I4, but got Unknown
		DisplayMode displayMode = GetDisplayMode(varRef, onlineApplication);
		return (IConverterToIEC)((int)displayMode switch
		{
			0 => s_binaryConverter, 
			2 => s_hexadecimalConverter, 
			_ => s_decimalConverter, 
		});
	}

	internal IConverterToIEC GetConverter()
	{
		//IL_0001: Unknown result type (might be due to invalid IL or missing references)
		//IL_0006: Unknown result type (might be due to invalid IL or missing references)
		//IL_0007: Unknown result type (might be due to invalid IL or missing references)
		//IL_0019: Expected I4, but got Unknown
		DisplayMode globalDisplayMode = GetGlobalDisplayMode();
		return (IConverterToIEC)((int)globalDisplayMode switch
		{
			0 => s_binaryConverter, 
			2 => s_hexadecimalConverter, 
			_ => s_decimalConverter, 
		});
	}

	internal DisplayMode GetGlobalDisplayMode()
	{
		return (DisplayMode)(OnlineOptionsHelper.DisplayMode switch
		{
			0 => 0, 
			2 => 2, 
			_ => 1, 
		});
	}

	internal void Clear()
	{
		_onlineVarRefToDisplayMode.Clear();
		_onlineVarRefsWithoutPragma.Clear();
	}

	private DisplayMode? GetDisplayModeFromPragma(IOnlineVarRef varRef, Guid onlineApplication)
	{
		//IL_00aa: Unknown result type (might be due to invalid IL or missing references)
		//IL_00b1: Invalid comparison between Unknown and I4
		try
		{
			if (varRef == null)
			{
				return null;
			}
			IExpression expression = varRef.Expression;
			IExpression3 val = (IExpression3)(object)((expression is IExpression3) ? expression : null);
			if (val == null)
			{
				return null;
			}
			ICompileContext compileContext = ((ILanguageModelManager21)APEnvironment.LanguageModelMgr).GetCompileContext(onlineApplication);
			if (compileContext == null)
			{
				return null;
			}
			IScope val2 = compileContext.CreateGlobalIScope();
			if (val2 == null)
			{
				return null;
			}
			IVariable variable = val.GetVariable(val2);
			if (variable == null)
			{
				return null;
			}
			string attributeValue = variable.GetAttributeValue("displaymode");
			if (attributeValue == null && variable.OriginalType != null && (int)((IType)variable.OriginalType).Class == 28)
			{
				ICompiledType originalType = variable.OriginalType;
				IUserdefType val3 = (IUserdefType)(object)((originalType is IUserdefType) ? originalType : null);
				ISignature val4 = val2[val3.SignatureId];
				if (val4 != null && val4.GetFlag((SignatureFlag)4))
				{
					attributeValue = val4.GetAttributeValue("displaymode");
				}
			}
			if (attributeValue == null)
			{
				return null;
			}
			switch (attributeValue.ToLowerInvariant())
			{
			case "bin":
			case "binary":
				return (DisplayMode)0;
			case "dec":
			case "decimal":
				return (DisplayMode)1;
			case "hex":
			case "hexadecimal":
				return (DisplayMode)2;
			default:
				return null;
			}
		}
		catch
		{
			return null;
		}
	}
}
