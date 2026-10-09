using _3S.CoDeSys.Core.LanguageModel;
using _3S.CoDeSys.InputAssistant;
using _3S.CoDeSys.Utilities;

namespace _3S.CoDeSys.NWLEditor;

public class BoxTypeTextCellContext : TextCellContext
{
	private bool _bFunctionBlockOnly;

	public bool FunctionBlockOnly
	{
		get
		{
			return _bFunctionBlockOnly;
		}
		set
		{
			_bFunctionBlockOnly = value;
		}
	}

	public override IInputAssistantCategory[] InputAssistantCategories
	{
		get
		{
			//IL_00ad: Unknown result type (might be due to invalid IL or missing references)
			//IL_00b7: Expected O, but got Unknown
			LList<IInputAssistantCategory> lList = new LList<IInputAssistantCategory>();
			IStructuredTypesInputAssistantCategory val = APEnvironment.CreateStructuredTypesInputAssistantCategory();
			((IInputAssistantCategory)val).Name = Strings.Functionblocks;
			((IInputAssistantCategory2)val).SetFlag((CategoryFlags)2, false);
			((IInputAssistantCategory2)val).SetFlag((CategoryFlags)4096, base.Adapter.InputAssistantEnableWithNamespace);
			val.POUTypes = base.Adapter.InputAssistantTypes;
			((IInputAssistantCategory2)val).SetFlag((CategoryFlags)262144, true);
			lList.Add((IInputAssistantCategory)(object)val);
			if (!_bFunctionBlockOnly)
			{
				IPOUsInputAssistantCategory val2 = APEnvironment.CreatePOUsInputAssistantCategory();
				((IInputAssistantCategory2)val2).SetFlag((CategoryFlags)32, false);
				val2.POUTypes = (Operator[])(object)new Operator[2]
				{
					(Operator)93,
					(Operator)87
				};
				lList.Add((IInputAssistantCategory)(object)val2);
				IFBDImplementationKeywordsInputAssistantCategory inputAssistantKeywordsCategory = base.Adapter.InputAssistantKeywordsCategory;
				((IInputAssistantCategory2)inputAssistantKeywordsCategory).SetFlag((CategoryFlags)131072, false);
				inputAssistantKeywordsCategory.CallbackOperator = new AcceptOperatorEventHandler(OnInputAssistantCallsAcceptFBDOperator);
				lList.Add((IInputAssistantCategory)(object)inputAssistantKeywordsCategory);
				if (!base.Adapter.IsSafetyBasicPOUObject)
				{
					lList.Add((IInputAssistantCategory)(object)base.Adapter.InputAssistantConversionOperatorsCategory);
				}
			}
			return lList.ToArray();
		}
	}

	public override bool bInputAssistant => true;

	private bool OnInputAssistantCallsAcceptFBDOperator(Operator op, string stOperator)
	{
		//IL_0000: Unknown result type (might be due to invalid IL or missing references)
		//IL_0003: Invalid comparison between Unknown and I4
		//IL_0007: Unknown result type (might be due to invalid IL or missing references)
		//IL_000d: Invalid comparison between Unknown and I4
		//IL_0011: Unknown result type (might be due to invalid IL or missing references)
		//IL_0017: Invalid comparison between Unknown and I4
		if ((int)op == 37)
		{
			return false;
		}
		if ((int)op == 234)
		{
			return false;
		}
		if ((int)op == 235)
		{
			return false;
		}
		return true;
	}
}
