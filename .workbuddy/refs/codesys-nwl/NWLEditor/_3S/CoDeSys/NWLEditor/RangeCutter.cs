using System;
using _3S.CoDeSys.NWLObject;

namespace _3S.CoDeSys.NWLEditor;

public class RangeCutter : IBoxTreeVisitor4, IBoxTreeVisitor3, IBoxTreeVisitor2, IBoxTreeVisitor
{
	private IBoxTree _ibtLeftTail;

	private IBoxTree _ibtLeftHead;

	private IBoxTree _ibtMiddleHead;

	private IBoxTree _ibtMiddleTail;

	private IBoxTree _ibtRightHead;

	private IBoxTree _ibtRightTail;

	private NWLCurrentSelection _selStart;

	private NWLCurrentSelection _selEnd;

	private INWLTypeProvider _typeProvider;

	private bool _bRightCutProcessed;

	private bool _bLeftCutProcessed;

	private IBoxTreeParallel _ibtpRight;

	private int _nTreeParallelRight;

	private IBoxTreeParallel _ibtpCurrent;

	private int _nTreeParallelCurrent;

	private bool _bInvalidOperation;

	private bool _bReverted;

	private NWLDisplayMode _dm;

	private int _nTreeIndex;

	public IBoxTree LeftTree => _ibtLeftTail;

	public IBoxTree MiddleTreeHead => _ibtMiddleHead;

	public IBoxTree MiddleTreeTail => _ibtMiddleTail;

	public IBoxTree RightTreeTail => _ibtRightTail;

	public IBoxTree RightTreeHead => _ibtRightHead;

	public bool InvalidOperation => _bInvalidOperation;

	public IBoxTreeParallel CurrentParallelBranch => _ibtpCurrent;

	public int TreeIndexOfCurrentParallelBranch => _nTreeParallelCurrent;

	public bool ReversedOrder => _bReverted;

	public RangeCutter(NWLCurrentSelection selStart, NWLCurrentSelection selEnd, INWLTypeProvider typeProvider, NWLDisplayMode dm)
	{
		//IL_0089: Unknown result type (might be due to invalid IL or missing references)
		//IL_008b: Unknown result type (might be due to invalid IL or missing references)
		if (selStart == null)
		{
			throw new ArgumentNullException("selStart");
		}
		if (selEnd == null)
		{
			throw new ArgumentNullException("selEnd");
		}
		if (selStart.IndexCurrentNetwork != selEnd.IndexCurrentNetwork && selStart.IndexNetworkItem != selEnd.IndexNetworkItem)
		{
			throw new ArgumentException("not the same tree");
		}
		_selStart = selStart;
		_selEnd = selEnd;
		_ibtLeftTail = null;
		_ibtLeftHead = null;
		_ibtMiddleHead = null;
		_ibtMiddleTail = null;
		_ibtRightHead = null;
		_ibtRightTail = null;
		_typeProvider = typeProvider;
		_dm = dm;
		_ibtpCurrent = null;
		_nTreeParallelCurrent = -1;
		_nTreeIndex = 0;
	}

	public void Visit(IBoxTreeParallel ibtp)
	{
		_ = _nTreeIndex;
		_nTreeIndex = 0;
		if (_bLeftCutProcessed)
		{
			return;
		}
		int nLeftCut = -1;
		int nRightCut = -1;
		bool flag = CheckCut((IBoxTree)(object)ibtp, out nLeftCut, out nRightCut);
		IBoxTree ibtRightTail = _ibtRightTail;
		IBoxTree ibtRightHead = _ibtRightHead;
		IBoxTree ibtMiddleTail = _ibtMiddleTail;
		IBoxTree ibtMiddleHead = _ibtMiddleHead;
		for (int i = 0; i < ibtp.Trees.Length; i++)
		{
			_nTreeParallelCurrent = i;
			_ibtpCurrent = ibtp;
			IBoxTree tree = ibtp.GetTree(i);
			_ibtRightHead = null;
			_ibtRightTail = null;
			_ibtMiddleHead = null;
			_ibtMiddleTail = null;
			tree.Visit((IBoxTreeVisitor)(object)this);
			if (_bRightCutProcessed && _bLeftCutProcessed)
			{
				return;
			}
		}
		_nTreeParallelCurrent = -1;
		_ibtpCurrent = null;
		_ibtRightTail = ibtRightTail;
		_ibtRightHead = ibtRightHead;
		_ibtMiddleTail = ibtMiddleTail;
		_ibtMiddleHead = ibtMiddleHead;
		if (!_bRightCutProcessed)
		{
			ConnectToRight((IBoxTree)(object)ibtp, _nTreeIndex);
			if (ibtp.Input != null)
			{
				if (flag)
				{
					RegisterRightCut();
				}
				ibtp.Input.Visit((IBoxTreeVisitor)(object)this);
			}
		}
		else
		{
			ConnectToMiddle((IBoxTree)(object)ibtp, _nTreeIndex);
			if (ibtp.Input != null)
			{
				ibtp.Input.Visit((IBoxTreeVisitor)(object)this);
			}
		}
	}

	public void Visit(IBoxTreeTerminator ibtt)
	{
		_ = _nTreeIndex;
		_nTreeIndex = 0;
		_ = _ibtMiddleTail;
	}

	public void VisitDemux(IBoxTreeDemux ibtdm)
	{
	}

	public void VisitMux(IBoxTreeMux ibtm)
	{
	}

	public void VisitOperand(IBoxTreeOperand ibto)
	{
		_ = _nTreeIndex;
		_nTreeIndex = 0;
		int nLeftCut;
		int nRightCut;
		bool flag = CheckCut((IBoxTree)(object)ibto, out nLeftCut, out nRightCut);
		if (!_bRightCutProcessed && flag)
		{
			_ibtMiddleTail = (IBoxTree)(object)ibto;
			RegisterRightCut();
		}
		if (_bLeftCutProcessed || !flag)
		{
			return;
		}
		NWLCurrentSelection nWLCurrentSelection = (_bReverted ? _selEnd : _selStart);
		if (_ibtMiddleTail == null && nWLCurrentSelection.PositionOfFocusedElement == Pos.Left)
		{
			_ibtMiddleTail = (IBoxTree)(object)ibto;
		}
		if (nWLCurrentSelection.TypeOfFocusedElement == 17592186044416L || nWLCurrentSelection.PositionOfFocusedElement == Pos.Right)
		{
			IBoxTreeTerminator val = APEnvironment.CreateBoxTreeTerminator();
			if (_ibtMiddleHead != null)
			{
				_ibtMiddleHead.SetInputTree(0, (IBoxTree)(object)val);
			}
			_ibtLeftTail = (IBoxTree)(object)ibto;
			RegisterLeftCut();
		}
		else
		{
			IBoxTreeTerminator ibtLeftTail = APEnvironment.CreateBoxTreeTerminator();
			_ibtLeftTail = (IBoxTree)(object)ibtLeftTail;
			RegisterLeftCut();
		}
	}

	public void VisitBox(IBoxTreeBox ibtb)
	{
		//IL_004e: Unknown result type (might be due to invalid IL or missing references)
		int nLeftCut = -1;
		int nRightCut = -1;
		CheckCut((IBoxTree)(object)ibtb, out nLeftCut, out nRightCut);
		int num = -1;
		int num2 = Math.Min(nLeftCut, nRightCut);
		num = Math.Max(nLeftCut, nRightCut);
		IBoxTree[] inputItemList = ibtb.InputItemList;
		int nTreeIndex = _nTreeIndex;
		if (_bLeftCutProcessed)
		{
			return;
		}
		bool flag = false;
		if (_typeProvider != null)
		{
			flag = _typeProvider.Wired(ibtb, _dm, (TypeHandlingMode)2, true, (string[])null);
		}
		if (_bRightCutProcessed)
		{
			if (flag)
			{
				if (num2 > -1 && num > -1)
				{
					num = num2;
				}
				if (num > -1)
				{
					if (num > 0)
					{
						CutBox(ibtb, num, out var ibtbLeft, out var ibtbRight);
						Connect((IBoxTree)(object)ibtbRight, nTreeIndex, bCut: true);
						Connect((IBoxTree)(object)ibtbLeft, 0, bCut: true);
					}
					else
					{
						Connect((IBoxTree)(object)ibtb, nTreeIndex, bCut: true);
					}
					return;
				}
				Connect((IBoxTree)(object)ibtb, nTreeIndex, bCut: false);
			}
			else
			{
				if (num > -1)
				{
					IBoxTreeTerminator val = APEnvironment.CreateBoxTreeTerminator();
					((IBoxTree)ibtb).SetInputTree(0, (IBoxTree)(object)val);
					Connect((IBoxTree)(object)ibtb, nTreeIndex, bCut: true);
					Connect(inputItemList[num], 0, bCut: true);
					return;
				}
				Connect((IBoxTree)(object)ibtb, nTreeIndex, bCut: false);
			}
		}
		else if (flag)
		{
			if (num > 0)
			{
				CutBox(ibtb, num, out var ibtbLeft2, out var ibtbRight2);
				if (num != num2)
				{
					Connect((IBoxTree)(object)ibtbRight2, nTreeIndex, bCut: true);
					((IBoxTree)ibtbLeft2).Visit((IBoxTreeVisitor)(object)this);
					return;
				}
				RegisterLeftCut();
				_ibtLeftTail = (IBoxTree)(object)ibtbLeft2;
				_ibtMiddleHead = (IBoxTree)(object)ibtbRight2;
				_ibtMiddleTail = (IBoxTree)(object)ibtbRight2;
				return;
			}
			if (num == -1)
			{
				Connect((IBoxTree)(object)ibtb, nTreeIndex, bCut: false);
			}
		}
		else
		{
			if (num == int.MaxValue)
			{
				Connect(null, 0, bCut: true);
				Connect((IBoxTree)(object)ibtb, nTreeIndex, num2 > -1);
			}
			else
			{
				Connect((IBoxTree)(object)ibtb, nTreeIndex, num > -1);
			}
			if (num2 > -1)
			{
				DoLeftCut(ibtb, num2, nTreeIndex);
			}
		}
		for (int num3 = inputItemList.Length - 1; num3 >= 0; num3--)
		{
			_nTreeIndex = num3;
			inputItemList[num3].Visit((IBoxTreeVisitor)(object)this);
		}
	}

	private void DoLeftCut(IBoxTreeBox ibtb, int nIndexOfLeftCutInput, int nTreeIndex)
	{
		if (ibtb.InputItemList != null && ibtb.InputItemList.Length != 0)
		{
			Connect(ibtb.InputItemList[0], 0, bCut: false);
		}
		if (_selStart.TypeOfFocusedElement == 17592186044416L || _selStart.TypeOfFocusedElement == 35184372088832L || (_selStart.TypeOfFocusedElement == 0L && _selStart.WorkObject is IBoxTreeTerminator))
		{
			IBoxTreeTerminator val = APEnvironment.CreateBoxTreeTerminator();
			_ibtMiddleHead.SetInputTree(0, (IBoxTree)(object)val);
		}
	}

	private void ConnectToRight(IBoxTree ibt, int nAtIndex)
	{
		if (_ibtRightTail == null)
		{
			_ibtRightHead = (_ibtRightTail = ibt);
			return;
		}
		_ibtRightHead.SetInputTree(nAtIndex, ibt);
		if (nAtIndex == 0)
		{
			_ibtRightHead = ibt;
		}
	}

	private void ConnectToMiddle(IBoxTree ibt, int nAtIndex)
	{
		if (_ibtMiddleTail == null)
		{
			_ibtMiddleHead = (_ibtMiddleTail = ibt);
			return;
		}
		_ibtMiddleHead.SetInputTree(nAtIndex, ibt);
		if (nAtIndex == 0)
		{
			_ibtMiddleHead = ibt;
		}
	}

	private void ConnectToLeft(IBoxTree ibt, int nAtIndex)
	{
		if (_ibtLeftTail == null)
		{
			_ibtLeftHead = (_ibtLeftTail = ibt);
			return;
		}
		_ibtLeftHead.SetInputTree(nAtIndex, ibt);
		if (nAtIndex == 0)
		{
			_ibtLeftHead = ibt;
		}
	}

	public void VisitAssign(IBoxTreeAssign ibta)
	{
		int nLeftCut;
		int nRightCut;
		bool bCut = CheckCut((IBoxTree)(object)ibta, out nLeftCut, out nRightCut);
		Connect((IBoxTree)(object)ibta, _nTreeIndex, bCut);
		ibta.RValue.Visit((IBoxTreeVisitor)(object)this);
	}

	private bool CheckCut(IBoxTree ibt, out int nLeftCut, out int nRightCut)
	{
		//IL_021d: Unknown result type (might be due to invalid IL or missing references)
		nLeftCut = -1;
		nRightCut = -1;
		if (ibt is IBoxTreeAssign)
		{
			IBoxTreeAssign val = (IBoxTreeAssign)(object)((ibt is IBoxTreeAssign) ? ibt : null);
			if (_selStart.Parent is IBoxTreeAssign && ((INWLItem)_selStart.Parent).Id == ((INWLItem)val).Id)
			{
				if (!_bRightCutProcessed)
				{
					_bReverted = true;
				}
				nLeftCut = (nRightCut = 0);
			}
			if (_selEnd.Parent is IBoxTreeAssign && ((INWLItem)_selEnd.Parent).Id == ((INWLItem)val).Id)
			{
				nLeftCut = (nRightCut = 0);
			}
		}
		else if (ibt is IBoxTreeOperand)
		{
			IBoxTreeOperand val2 = (IBoxTreeOperand)(object)((ibt is IBoxTreeOperand) ? ibt : null);
			if (_selStart.WorkObject is IBoxTreeOperand && ((INWLItem)/*isinst with value type is only supported in some contexts*/).Id == ((INWLItem)val2).Id)
			{
				nLeftCut = 0;
			}
			if (_selEnd.WorkObject is IBoxTreeOperand && ((INWLItem)/*isinst with value type is only supported in some contexts*/).Id == ((INWLItem)val2).Id)
			{
				nRightCut = 0;
			}
			if (nLeftCut == nRightCut && nLeftCut > -1 && _selEnd.PositionOfFocusedElement == Pos.Left)
			{
				_bReverted = true;
			}
			if (nLeftCut == -1 && nRightCut == 0 && _bRightCutProcessed)
			{
				_bReverted = true;
			}
		}
		else if (ibt is IBoxTreeBox)
		{
			IBoxTreeBox val3 = (IBoxTreeBox)(object)((ibt is IBoxTreeBox) ? ibt : null);
			IBoxTree[] inputItemList = val3.InputItemList;
			object workObject = _selStart.WorkObject;
			IBoxTree val4 = (IBoxTree)((workObject is IBoxTree) ? workObject : null);
			for (int i = 0; i < inputItemList.Length; i++)
			{
				if (val4 != null && ((INWLItem)inputItemList[i]).Id == ((INWLItem)val4).Id)
				{
					nLeftCut = i;
					break;
				}
			}
			object workObject2 = _selEnd.WorkObject;
			IBoxTree val5 = (IBoxTree)((workObject2 is IBoxTree) ? workObject2 : null);
			for (int j = 0; j < inputItemList.Length; j++)
			{
				if (val5 != null && ((INWLItem)inputItemList[j]).Id == ((INWLItem)val5).Id)
				{
					nRightCut = j;
					if (!_bRightCutProcessed && nLeftCut > -1 && nLeftCut != nRightCut)
					{
						_bReverted = true;
					}
					break;
				}
			}
			bool flag = false;
			if (_typeProvider != null)
			{
				flag = _typeProvider.Wired(val3, _dm, (TypeHandlingMode)2, true, (string[])null);
			}
			if (flag)
			{
				if (nLeftCut > -1 && inputItemList.Length > 1 && _selStart.PositionOfFocusedElement == Pos.Right)
				{
					nLeftCut++;
				}
				else if ((_selStart.Parent == null || _selStart.Parent is IBoxTreeParallel) && _selStart.WorkObject is IBoxTreeBox && ((INWLItem)/*isinst with value type is only supported in some contexts*/).Id == ((INWLItem)val3).Id)
				{
					nLeftCut = inputItemList.Length;
				}
				if (nRightCut > -1 && inputItemList.Length > 1 && _selEnd.PositionOfFocusedElement == Pos.Right)
				{
					nRightCut++;
				}
				else if ((_selEnd.Parent == null || _selEnd.Parent is IBoxTreeParallel) && _selEnd.WorkObject is IBoxTreeBox && ((INWLItem)/*isinst with value type is only supported in some contexts*/).Id == ((INWLItem)val3).Id)
				{
					nRightCut = inputItemList.Length;
				}
			}
			else
			{
				if (_selStart.WorkObject is IBoxTreeOperand && _selStart.PositionOfFocusedElement == Pos.Left)
				{
					nLeftCut = -1;
				}
				if (_selEnd.WorkObject is IBoxTreeOperand && _selEnd.PositionOfFocusedElement == Pos.Left)
				{
					nRightCut = -1;
				}
				if (nRightCut == -1 && _selEnd.WorkObject is IBoxTreeBox && ((INWLItem)/*isinst with value type is only supported in some contexts*/).Id == ((INWLItem)ibt).Id && _selEnd.Parent == null)
				{
					nRightCut = int.MaxValue;
				}
				if (nLeftCut == -1 && _selStart.WorkObject is IBoxTreeBox && ((INWLItem)/*isinst with value type is only supported in some contexts*/).Id == ((INWLItem)ibt).Id && _selStart.Parent == null)
				{
					nLeftCut = int.MaxValue;
				}
			}
		}
		else if (ibt is IBoxTreeParallel)
		{
			IBoxTreeParallel val6 = (IBoxTreeParallel)(object)((ibt is IBoxTreeParallel) ? ibt : null);
			if (_selStart.Parent is IBoxTreeParallel && ((INWLItem)_selStart.Parent).Id == ((INWLItem)val6).Id && _selStart.IndexInParent == -1)
			{
				nLeftCut = (nRightCut = int.MaxValue);
			}
			if (_selEnd.Parent is IBoxTreeParallel && ((INWLItem)_selEnd.Parent).Id == ((INWLItem)val6).Id && _selEnd.IndexInParent == -1)
			{
				nLeftCut = (nRightCut = int.MaxValue);
			}
		}
		if (nLeftCut <= -1)
		{
			return nRightCut > -1;
		}
		return true;
	}

	private void Connect(IBoxTree ibt, int nAtIndex, bool bCut)
	{
		if (!_bRightCutProcessed)
		{
			ConnectToRight(ibt, nAtIndex);
		}
		else if (!_bLeftCutProcessed)
		{
			ConnectToMiddle(ibt, nAtIndex);
		}
		else
		{
			ConnectToLeft(ibt, nAtIndex);
		}
		if (bCut)
		{
			if (!_bRightCutProcessed)
			{
				RegisterRightCut();
			}
			else if (!_bLeftCutProcessed)
			{
				RegisterLeftCut();
			}
		}
	}

	public static void CutBox(IBoxTreeBox ibtb, int nIndex, out IBoxTreeBox ibtbLeft, out IBoxTreeBox ibtbRight)
	{
		//IL_001e: Unknown result type (might be due to invalid IL or missing references)
		//IL_004c: Unknown result type (might be due to invalid IL or missing references)
		IBoxTree[] inputItemList = ibtb.InputItemList;
		ibtbLeft = (IBoxTreeBox)(object)APEnvironment.CreateBoxTreeBox();
		ibtbLeft.BoxType = ibtb.BoxType;
		ibtbLeft.CallType = ibtb.CallType;
		ibtbLeft.Instance.OperandExpr = null;
		ibtbRight = (IBoxTreeBox)(object)APEnvironment.CreateBoxTreeBox();
		ibtbRight.BoxType = ibtb.BoxType;
		ibtbRight.CallType = ibtb.CallType;
		ibtbRight.Instance.OperandExpr = null;
		IBoxTreeBox obj = ibtbLeft;
		IBoxTreeBox6 val = (IBoxTreeBox6)(object)((obj is IBoxTreeBox6) ? obj : null);
		IBoxTreeBox obj2 = ibtbRight;
		IBoxTreeBox6 val2 = (IBoxTreeBox6)(object)((obj2 is IBoxTreeBox6) ? obj2 : null);
		IBoxTreeBox6 val3 = (IBoxTreeBox6)(object)((ibtb is IBoxTreeBox6) ? ibtb : null);
		int num = 0;
		for (int i = 0; i < inputItemList.Length; i++)
		{
			if (i < nIndex)
			{
				ibtbLeft.AppendInputItem(inputItemList[i]);
				if (val != null && val3 != null)
				{
					val.SetInputFlag(i, val3.InputFlags[i]);
				}
			}
			else
			{
				ibtbRight.AppendInputItem(inputItemList[i]);
				if (val2 != null && val2 != null)
				{
					val2.SetInputFlag(num++, val3.InputFlags[i]);
				}
			}
		}
		if (ibtbLeft.InputItemList.Length == 1 && ibtbLeft.InputItemList[0] is IBoxTreeBox)
		{
			IBoxTree obj3 = ibtbLeft.InputItemList[0];
			ibtbLeft = (IBoxTreeBox)(object)((obj3 is IBoxTreeBox) ? obj3 : null);
		}
	}

	private void RegisterRightCut()
	{
		_bRightCutProcessed = true;
		_ibtpRight = _ibtpCurrent;
		_nTreeParallelRight = _nTreeParallelCurrent;
	}

	private void RegisterLeftCut()
	{
		_bLeftCutProcessed = true;
		if (_ibtpCurrent != _ibtpRight || _nTreeParallelCurrent != _nTreeParallelRight)
		{
			_bInvalidOperation = true;
		}
	}
}
