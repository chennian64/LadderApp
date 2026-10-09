using System;
using _3S.CoDeSys.NWLObject;

namespace _3S.CoDeSys.NWLEditor;

internal class TypeAnalyzer : IBoxTreeVisitor4, IBoxTreeVisitor3, IBoxTreeVisitor2, IBoxTreeVisitor
{
	private NWLCurrentSelection _nwlCurSel;

	private int _nActualSubnetwork;

	public string Type { get; private set; }

	public TypeAnalyzer(NWLCurrentSelection nwlCurSel)
	{
		Type = null;
		_nwlCurSel = nwlCurSel;
		_nActualSubnetwork = nwlCurSel.IndexNetworkItem;
	}

	public void VisitOperand(IBoxTreeOperand ibto)
	{
		Type = ibto.Operand.Type;
	}

	public void VisitBox(IBoxTreeBox ibtb)
	{
		//IL_006d: Unknown result type (might be due to invalid IL or missing references)
		//IL_0074: Invalid comparison between Unknown and I4
		//IL_0077: Unknown result type (might be due to invalid IL or missing references)
		//IL_007e: Invalid comparison between Unknown and I4
		bool? flag = null;
		if (_nwlCurSel.WorkObject is IOperand)
		{
			flag = ((!(_nwlCurSel.WorkObject is IOperand2)) ? new bool?(false) : new bool?(((IOperand2)/*isinst with value type is only supported in some contexts*/).IsLValue));
		}
		if (_nwlCurSel.PositionInBox == PositionInBox.Instance)
		{
			Type = ibtb.BoxType;
			if ((int)ibtb.CallType != 60 && (int)ibtb.CallType != 118)
			{
				return;
			}
			string typePrefix = Common.GetTypePrefix(Type, Common.NWLEditorInFront.ObjectGuid);
			if (!string.IsNullOrEmpty(typePrefix))
			{
				Type = typePrefix;
				return;
			}
			int num = Type.LastIndexOf('.');
			if (num > 0)
			{
				Type = Type.Substring(0, num);
			}
			return;
		}
		Common.GetBoxTypes(ibtb, Guid.Empty, out var stInputTypes, out var stOutputTypes);
		if (!flag.HasValue || (flag.HasValue && flag.Value))
		{
			int num2 = -1;
			if (((INWLItem)ibtb).Id == ((INWLItem)_nwlCurSel.Parent).Id)
			{
				num2 = _nwlCurSel.IndexInParent;
			}
			else
			{
				int? boxMainOutputIndex = Common.GetBoxMainOutputIndex(ibtb);
				if (boxMainOutputIndex.HasValue)
				{
					num2 = boxMainOutputIndex.Value;
				}
			}
			if (num2 != -1 && num2 < stOutputTypes.Length)
			{
				Type = stOutputTypes[num2];
			}
		}
		else if (_nwlCurSel.IndexInParent < stInputTypes.Length)
		{
			Type = stInputTypes[_nwlCurSel.IndexInParent];
			int num3 = Type.IndexOf("[REF]");
			if (num3 > 0)
			{
				Type = Type.Substring(0, num3);
			}
		}
	}

	public void VisitAssign(IBoxTreeAssign ibta)
	{
		ibta.RValue.Visit((IBoxTreeVisitor)(object)this);
	}

	public void VisitDemux(IBoxTreeDemux ibtdm)
	{
		if (ibtdm.Input != null)
		{
			ibtdm.Input.Visit((IBoxTreeVisitor)(object)this);
			return;
		}
		BranchInformation inputBranchBySource = Common.GetInputBranchBySource(new BranchExplorer(_nwlCurSel.CurrentNetwork).Branches, _nActualSubnetwork);
		_nActualSubnetwork = inputBranchBySource.Source;
		_nwlCurSel.CurrentNetwork.GetTree(_nActualSubnetwork).Visit((IBoxTreeVisitor)(object)this);
	}

	public void VisitMux(IBoxTreeMux ibtm)
	{
	}

	public void Visit(IBoxTreeTerminator ibtt)
	{
	}

	public void Visit(IBoxTreeParallel ibtp)
	{
		if (ibtp.Input != null)
		{
			ibtp.Input.Visit((IBoxTreeVisitor)(object)this);
		}
		if (Type == null)
		{
			IBoxTree[] trees = ibtp.Trees;
			for (int i = 0; i < trees.Length; i++)
			{
				trees[i].Visit((IBoxTreeVisitor)(object)this);
			}
		}
	}
}
