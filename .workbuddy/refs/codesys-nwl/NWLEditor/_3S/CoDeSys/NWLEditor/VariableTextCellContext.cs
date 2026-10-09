using _3S.CoDeSys.Core.LanguageModel;
using _3S.CoDeSys.InputAssistant;
using _3S.CoDeSys.Utilities;

namespace _3S.CoDeSys.NWLEditor;

public class VariableTextCellContext : TextCellContext
{
	private bool _bLValue;

	public override IInputAssistantCategory[] InputAssistantCategories
	{
		get
		{
			//IL_0153: Unknown result type (might be due to invalid IL or missing references)
			//IL_015d: Expected O, but got Unknown
			LList<IInputAssistantCategory> lList = new LList<IInputAssistantCategory>();
			IVariablesInputAssistantCategory val = APEnvironment.CreateVariablesInputAssistantCategory();
			if (_bLValue)
			{
				((IInputAssistantCategory2)val).SetFlag((CategoryFlags)1, false);
			}
			((IInputAssistantCategory2)val).SetFlag((CategoryFlags)4096, base.Adapter.InputAssistantEnableWithNamespace);
			((IInputAssistantCategory2)val).SetFlag((CategoryFlags)16384, base.Adapter.InputAssistantShowAddressColumn);
			lList.Add((IInputAssistantCategory)(object)val);
			if (base.Adapter.InputAssistantSeparateLocalAndGlobalVars)
			{
				((IInputAssistantCategory)val).Name = Strings.InputAssistantCategory_LocalVariables_Name;
				if (base.Adapter.InputAssistantCallbackSignatureOnlyLocal != null)
				{
					val.CallbackSignature = base.Adapter.InputAssistantCallbackSignatureOnlyLocal;
				}
				if (base.Adapter.InputAssistantCallbackVariableOnlyLocal != null)
				{
					val.CallbackVariable = base.Adapter.InputAssistantCallbackVariableOnlyLocal;
				}
				IVariablesInputAssistantCategory val2 = APEnvironment.CreateVariablesInputAssistantCategory();
				((IInputAssistantCategory)val2).Name = Strings.InputAssistantCategory_GlobalVariables_Name;
				if (base.Adapter.InputAssistantCallbackSignatureOnlyGlobal != null)
				{
					val2.CallbackSignature = base.Adapter.InputAssistantCallbackSignatureOnlyGlobal;
				}
				if (base.Adapter.InputAssistantCallbackVariableOnlyLocal != null)
				{
					val2.CallbackVariable = base.Adapter.InputAssistantCallbackVariableOnlyLocal;
				}
				((IInputAssistantCategory2)val2).SetFlag((CategoryFlags)4096, base.Adapter.InputAssistantEnableWithNamespace);
				((IInputAssistantCategory2)val2).SetFlag((CategoryFlags)16384, base.Adapter.InputAssistantShowAddressColumn);
				lList.Add((IInputAssistantCategory)(object)val2);
			}
			if (base.Adapter.InputAssistantUseKeywordsInVariables)
			{
				IFBDImplementationKeywordsInputAssistantCategory inputAssistantKeywordsCategory = base.Adapter.InputAssistantKeywordsCategory;
				((IInputAssistantCategory2)inputAssistantKeywordsCategory).SetFlag((CategoryFlags)131072, true);
				inputAssistantKeywordsCategory.CallbackOperator = new AcceptOperatorEventHandler(OnInputAssistantCallsAcceptFBDOperator);
				lList.Add((IInputAssistantCategory)(object)inputAssistantKeywordsCategory);
			}
			return lList.ToArray();
		}
	}

	public bool IsLValue
	{
		get
		{
			return _bLValue;
		}
		set
		{
			_bLValue = value;
		}
	}

	public override bool bInputAssistant => true;

	private bool OnInputAssistantCallsAcceptFBDOperator(Operator op, string stOperator)
	{
		//IL_0000: Unknown result type (might be due to invalid IL or missing references)
		//IL_0003: Invalid comparison between Unknown and I4
		if ((int)op == 37)
		{
			return false;
		}
		return true;
	}
}
