using _3S.CoDeSys.Core.LanguageModel;
using _3S.CoDeSys.NWLObject;

namespace _3S.CoDeSys.NWLEditor;

public class BoxTreeSafetySetter : IBoxTreeVisitor4, IBoxTreeVisitor3, IBoxTreeVisitor2, IBoxTreeVisitor
{
	private ISignature _isign;

	private IPreCompileContext _precom;

	private bool _bTopLevel;

	private INetwork _inw;

	private int _iSubNetworkIndex;

	private bool _bSafeFeedback = true;

	public BoxTreeSafetySetter(ISignature isign, IPreCompileContext precom, INetwork inw, int iSubNetworkIndex)
	{
		_isign = isign;
		_precom = precom;
		_bTopLevel = true;
		_inw = inw;
		_iSubNetworkIndex = iSubNetworkIndex;
	}

	public void SetOperandSafeInfo(IOperand iop)
	{
		_bSafeFeedback = true;
		if (iop == null)
		{
			return;
		}
		bool flag = false;
		if (_precom != null && _isign != null && iop.OperandExpr != null)
		{
			flag = Common.IsSafeType(iop.Type);
			if (!flag)
			{
				IIdentifierInfo[] identifierInfo = _precom.GetIdentifierInfo(_isign.ObjectGuid, iop.OperandExpr);
				if (identifierInfo != null && identifierInfo.Length >= 1 && identifierInfo[0] != null && identifierInfo[0].Type != null)
				{
					iop.Type = ((object)identifierInfo[0].Type).ToString();
					flag = identifierInfo[0].Type is ISafetyType;
				}
			}
		}
		((ISafetyNWLItem)((iop is ISafetyNWLItem) ? iop : null)).Safe = flag;
	}

	public void VisitOperand(IBoxTreeOperand ibto)
	{
		_bSafeFeedback = true;
		SetOperandSafeInfo(ibto.Operand);
		_003F val = ((ibto is ISafetyNWLItem) ? ibto : null);
		IOperand operand = ibto.Operand;
		((ISafetyNWLItem)val).Safe = ((ISafetyNWLItem)((operand is ISafetyNWLItem) ? operand : null)).Safe;
	}

	public void VisitBox(IBoxTreeBox ibtb)
	{
		//IL_003f: Unknown result type (might be due to invalid IL or missing references)
		//IL_0045: Invalid comparison between Unknown and I4
		_bSafeFeedback = true;
		string[] types = ibtb.InputParams.Types;
		_ = ibtb.OutputParams.Types;
		if (ibtb.Instance != null)
		{
			_ = ibtb.Instance.OperandExpr != null;
		}
		else
			_ = 0;
		bool flag = (int)Common.GetOperator(ibtb.BoxType) > 0;
		bool flag2 = true;
		bool flag3 = false;
		bool bSafeFeedback = _bSafeFeedback;
		IBoxTree[] inputItemList = ibtb.InputItemList;
		IOperand[] list = ibtb.Outputs.List;
		int num = -1;
		_bTopLevel = false;
		for (int i = 0; i < list.Length; i++)
		{
			if (list[i] == null)
			{
				num = i;
			}
			SetOperandSafeInfo(list[i]);
		}
		for (int j = 0; j < inputItemList.Length; j++)
		{
			bool flag4 = types != null && types.Length > j && Common.IsSafeType(types[j]);
			_bSafeFeedback = flag4 || (flag && bSafeFeedback);
			bool bSafeFeedback2 = _bSafeFeedback;
			inputItemList[j].Visit((IBoxTreeVisitor)(object)this);
			_bSafeFeedback = bSafeFeedback2;
			IBoxTree obj = inputItemList[j];
			bool flag5 = ((ISafetyNWLItem)((obj is ISafetyNWLItem) ? obj : null)).Safe && _bSafeFeedback;
			flag2 = flag2 && flag5;
			flag3 = flag3 || flag5;
		}
		bool flag6 = false;
		if (num > -1 && !flag)
		{
			if (ibtb.OutputParams.Types.Length > num)
			{
				((ISafetyNWLItem)((ibtb is ISafetyNWLItem) ? ibtb : null)).Safe = Common.IsSafeType(ibtb.OutputParams.Types[num]);
			}
		}
		else if (flag)
		{
			string boxType = ibtb.BoxType;
			flag6 = ((!(boxType == "AND")) ? flag2 : flag3);
			((ISafetyNWLItem)((ibtb is ISafetyNWLItem) ? ibtb : null)).Safe = flag6;
		}
		_bSafeFeedback = bSafeFeedback;
	}

	public void VisitAssign(IBoxTreeAssign ibta)
	{
		_bSafeFeedback = true;
		bool flag = true;
		IOperand[] list = ibta.Outputs.List;
		foreach (IOperand val in list)
		{
			if (val.Flags.Return || val.Flags.Jump)
			{
				flag = true;
			}
			SetOperandSafeInfo(val);
			flag = flag || ((ISafetyNWLItem)((val is ISafetyNWLItem) ? val : null)).Safe;
		}
		if (!_bTopLevel)
		{
			flag = flag || _bSafeFeedback;
		}
		_bSafeFeedback = flag;
		_bTopLevel = false;
		ibta.RValue.Visit((IBoxTreeVisitor)(object)this);
		_003F val2 = ((ibta is ISafetyNWLItem) ? ibta : null);
		IBoxTree rValue = ibta.RValue;
		((ISafetyNWLItem)val2).Safe = ((ISafetyNWLItem)((rValue is ISafetyNWLItem) ? rValue : null)).Safe && flag;
		foreach (IOperand val3 in list)
		{
			if (val3.Flags.Return || val3.Flags.Jump)
			{
				((ISafetyNWLItem)((val3 is ISafetyNWLItem) ? val3 : null)).Safe = ((ISafetyNWLItem)((ibta is ISafetyNWLItem) ? ibta : null)).Safe;
			}
		}
	}

	public void Visit(IBoxTreeParallel ibtp)
	{
		bool safe = false;
		if (ibtp.Input != null)
		{
			ibtp.Input.Visit((IBoxTreeVisitor)(object)this);
			IBoxTree input = ibtp.Input;
			safe = ((ISafetyNWLItem)((input is ISafetyNWLItem) ? input : null)).Safe;
		}
		bool flag = true;
		bool flag2 = true;
		IBoxTree[] trees = ibtp.Trees;
		foreach (IBoxTree obj in trees)
		{
			flag = false;
			obj.Visit((IBoxTreeVisitor)(object)this);
			bool safe2 = ((ISafetyNWLItem)((obj is ISafetyNWLItem) ? obj : null)).Safe;
			flag2 = flag2 && safe2;
		}
		if (flag)
		{
			((ISafetyNWLItem)((ibtp is ISafetyNWLItem) ? ibtp : null)).Safe = safe;
		}
		else
		{
			((ISafetyNWLItem)((ibtp is ISafetyNWLItem) ? ibtp : null)).Safe = flag2;
		}
	}

	public void Visit(IBoxTreeTerminator ibtt)
	{
		if (ibtt.Input != null && ibtt.Input is IBoxTreeParallel)
		{
			_003F val = ((ibtt is ISafetyNWLItem) ? ibtt : null);
			IBoxTree input = ((IBoxTreeParallel)/*isinst with value type is only supported in some contexts*/).Input;
			((ISafetyNWLItem)val).Safe = ((ISafetyNWLItem)((input is ISafetyNWLItem) ? input : null)).Safe;
		}
	}

	public void VisitDemux(IBoxTreeDemux ibtdm)
	{
		if (ibtdm.Input != null)
		{
			ibtdm.Input.Visit((IBoxTreeVisitor)(object)this);
			_003F val = ((ibtdm is ISafetyNWLItem) ? ibtdm : null);
			IBoxTree input = ibtdm.Input;
			((ISafetyNWLItem)val).Safe = ((ISafetyNWLItem)((input is ISafetyNWLItem) ? input : null)).Safe;
		}
		else if (_inw != null)
		{
			BranchExplorer branchExplorer = new BranchExplorer(_inw);
			_ = branchExplorer.Branches;
			BranchInformation inputBranchBySource = Common.GetInputBranchBySource(branchExplorer.Branches, _iSubNetworkIndex);
			IBoxTree tree = _inw.GetTree(inputBranchBySource.Source);
			((ISafetyNWLItem)((ibtdm is ISafetyNWLItem) ? ibtdm : null)).Safe = ((ISafetyNWLItem)((tree is ISafetyNWLItem) ? tree : null)).Safe;
		}
	}

	public void VisitMux(IBoxTreeMux ibtm)
	{
	}
}
