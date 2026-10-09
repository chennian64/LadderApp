#define DEBUG
using System;
using System.Diagnostics;
using _3S.CoDeSys.NWLObject;
using _3S.CoDeSys.Utilities;

namespace _3S.CoDeSys.NWLEditor;

public class NWLCurrentSelection : IBoxTreeVisitor4, IBoxTreeVisitor3, IBoxTreeVisitor2, IBoxTreeVisitor
{
	private int _iIndexCurrentNetwork;

	private INetwork _inw;

	private IBoxTree _ibtParent;

	private IBoxTree _ibtParentParent;

	private int _iIndexInParent;

	private int _iIndexInParentParent;

	private int _iIndexNetworkItem;

	private object _objFocused;

	private long _idFocused;

	private long _lTypeFocused;

	private Pos _posFocused;

	private INWLItem[] _selectedItems;

	private long[] _selectedItemsIds;

	private long[] _selectedItemsType;

	private LList<int> _selectedNetworkItems;

	private PositionInBox _position;

	private int _nCurrentSubnetwork;

	private bool _bInParallelBranchInternal;

	public int IndexCurrentNetwork => _iIndexCurrentNetwork;

	public int IndexNetworkItem => _iIndexNetworkItem;

	public INetwork CurrentNetwork => _inw;

	public IBoxTree Parent => _ibtParent;

	public IBoxTree ParentParent => _ibtParentParent;

	public int IndexInParent => _iIndexInParent;

	public int IndexInParentParent => _iIndexInParentParent;

	public object WorkObject => _objFocused;

	public long TypeOfFocusedElement => _lTypeFocused;

	public Pos PositionOfFocusedElement => _posFocused;

	public INWLItem[] SelectedItems => _selectedItems;

	public long[] TypeOfSelectedItems => _selectedItemsType;

	public LList<int> SelectedNetworkItems => _selectedNetworkItems;

	public PositionInBox PositionInBox => _position;

	public bool InParallelBranch { get; private set; }

	public NWLCurrentSelection(string[] stSelectedElementsArgs, int iStartArgs, INWLImplementationObject implObjDisplay, bool bCloneNetwork)
	{
		_iIndexCurrentNetwork = -1;
		_ibtParent = null;
		_iIndexInParent = -1;
		_ibtParentParent = null;
		_iIndexInParentParent = -1;
		_objFocused = null;
		_lTypeFocused = -1L;
		_position = PositionInBox.None;
		_selectedNetworkItems = new LList<int>();
		Debug.Assert(stSelectedElementsArgs.Length >= iStartArgs + 2);
		ArgumentsInfo argumentsInfo = new ArgumentsInfo(iStartArgs, stSelectedElementsArgs);
		LList<long> lList = new LList<long>();
		lList.AddRange(argumentsInfo.SelectedNetworks);
		for (int i = 0; i < argumentsInfo.IdPositionsSelectedElements.Length; i++)
		{
			lList.Add(argumentsInfo.IdPositionsSelectedElements[i].Id);
		}
		int count = lList.Count;
		_selectedItems = (INWLItem[])(object)new INWLItem[count];
		_selectedItemsIds = new long[count];
		_selectedItemsType = new long[count];
		for (int j = 0; j < count; j++)
		{
			NWLElementPosition.Split(lList[j], out _selectedItemsIds[j], out _selectedItemsType[j]);
		}
		_inw = null;
		long focusedNetwork = argumentsInfo.FocusedNetwork;
		long num = -1L;
		if (focusedNetwork != -1)
		{
			num = NWLElementPosition.GetItemId(focusedNetwork);
		}
		if (implObjDisplay == null || num == -1)
		{
			return;
		}
		INetwork[] networkList = implObjDisplay.NetworkList;
		for (int k = 0; k < networkList.Length; k++)
		{
			INetwork val = networkList[k];
			RecordSelectedItem((INWLItem)(object)val);
			if (((INWLItem)val).Id == num)
			{
				_inw = val;
				_iIndexCurrentNetwork = k;
			}
		}
		if (_inw != null && bCloneNetwork)
		{
			if (_inw is ICloneable cloneable)
			{
				ref INetwork inw = ref _inw;
				object obj = cloneable.Clone();
				inw = (INetwork)((obj is INetwork) ? obj : null);
			}
			INetwork inw2 = _inw;
			INetworkWithIL val2 = (INetworkWithIL)(object)((inw2 is INetworkWithIL) ? inw2 : null);
			if (val2 != null)
			{
				if (val2.ILActive)
				{
					val2.ILValid = true;
				}
				else
				{
					val2.FBDValid = true;
				}
			}
		}
		long id = argumentsInfo.IdPositionFocusedElement.Id;
		_posFocused = argumentsInfo.IdPositionFocusedElement.Pos;
		if (id != -1)
		{
			NWLElementPosition.Split(id, out _idFocused, out _lTypeFocused);
		}
		if (_iIndexCurrentNetwork == -1 || _inw == null)
		{
			return;
		}
		INetwork inw3 = _inw;
		INetworkWithIL val3 = (INetworkWithIL)(object)((inw3 is INetworkWithIL) ? inw3 : null);
		if (val3 != null && val3.ILActive)
		{
			for (int l = 0; l < val3.ILLineCount; l++)
			{
				IILStatement iLLine = val3.GetILLine(l);
				RecordSelectedItem((INWLItem)(object)iLLine);
				RecordSelectedItem((INWLItem)(object)iLLine.Operand);
				if (((INWLItem)iLLine).Id == _idFocused)
				{
					_iIndexInParent = l;
					_objFocused = iLLine;
					break;
				}
				if (((INWLItem)iLLine.Operand).Id == _idFocused)
				{
					_iIndexInParent = l;
					_objFocused = iLLine.Operand;
					break;
				}
			}
			return;
		}
		_iIndexNetworkItem = -1;
		for (int m = 0; m < _inw.NetworkItemCount; m++)
		{
			_nCurrentSubnetwork = m;
			IBoxTree tree = _inw.GetTree(m);
			if (_objFocused == null)
			{
				_iIndexNetworkItem = m;
			}
			if (tree != null)
			{
				bool num2 = _objFocused != null;
				if (_idFocused != -1)
				{
					tree.Visit((IBoxTreeVisitor)(object)this);
				}
				if (!num2 && _objFocused != null && _ibtParent == null)
				{
					_iIndexInParent = _iIndexNetworkItem;
				}
			}
		}
	}

	private void RecordSelectedItem(INWLItem item)
	{
		if (item == null)
		{
			return;
		}
		for (int i = 0; i < _selectedItemsIds.Length; i++)
		{
			if (item.Id == _selectedItemsIds[i])
			{
				_selectedItems[i] = item;
				_selectedNetworkItems.Add(_nCurrentSubnetwork);
			}
		}
	}

	public void VisitOperand(IBoxTreeOperand ibto)
	{
		RecordSelectedItem((INWLItem)(object)ibto);
		RecordSelectedItem((INWLItem)(object)ibto.Operand);
		if (_objFocused == null && ibto != null && ((INWLItem)ibto).Id == _idFocused)
		{
			SetFocusedObject(ibto);
			if (_ibtParent is IBoxTreeBox)
			{
				_position = PositionInBox.Input;
			}
		}
		else if (_objFocused == null && ibto != null && ibto.Operand != null && ((INWLItem)ibto.Operand).Id == _idFocused)
		{
			SetFocusedObject(ibto.Operand);
			if (_ibtParent is IBoxTreeBox)
			{
				_position = PositionInBox.Input;
			}
		}
	}

	public void VisitBox(IBoxTreeBox ibtb)
	{
		//IL_0021: Unknown result type (might be due to invalid IL or missing references)
		//IL_00be: Unknown result type (might be due to invalid IL or missing references)
		//IL_00cb: Unknown result type (might be due to invalid IL or missing references)
		if (ibtb == null)
		{
			return;
		}
		RecordSelectedItem((INWLItem)(object)ibtb);
		RecordSelectedItem((INWLItem)(object)ibtb.Instance);
		if (ibtb is IBoxTreeBox7)
		{
			RecordSelectedItem((INWLItem)(object)((IBoxTreeBox7)ibtb).STSnippet);
		}
		if (_objFocused == null && ((INWLItem)ibtb).Id == _idFocused)
		{
			SetFocusedObject(ibtb);
		}
		if (_objFocused == null && ibtb.Instance != null && ((INWLItem)ibtb.Instance).Id == _idFocused)
		{
			SetFocusedObject(ibtb.Instance);
			_iIndexInParentParent = _iIndexInParent;
			_iIndexInParent = 65535;
			_position = PositionInBox.Instance;
			_ibtParentParent = _ibtParent;
			_ibtParent = (IBoxTree)(object)ibtb;
		}
		if (_objFocused == null && ibtb is IBoxTreeBox7 && ((IBoxTreeBox7)ibtb).STSnippet != null && ((INWLItem)((IBoxTreeBox7)ibtb).STSnippet).Id == _idFocused)
		{
			SetFocusedObject(ibtb);
			_iIndexInParentParent = _iIndexInParent;
			_position = PositionInBox.None;
			_ibtParentParent = null;
		}
		IOperand[] list = ibtb.Outputs.List;
		for (int i = 0; i < list.Length; i++)
		{
			IOperand val = list[i];
			RecordSelectedItem((INWLItem)(object)val);
			if (_objFocused == null && val != null && ((INWLItem)val).Id == _idFocused)
			{
				SetFocusedObject(val);
				_iIndexInParentParent = _iIndexInParent;
				_iIndexInParent = i;
				_ibtParentParent = _ibtParent;
				_ibtParent = (IBoxTree)(object)ibtb;
				_position = PositionInBox.Output;
			}
		}
		IBoxTree[] inputItemList = ibtb.InputItemList;
		IBoxTree ibtParentParent = _ibtParentParent;
		int iIndexInParentParent = _iIndexInParentParent;
		if (_objFocused == null)
		{
			_ibtParentParent = _ibtParent;
			_iIndexInParentParent = _iIndexInParent;
			_ibtParent = (IBoxTree)(object)ibtb;
		}
		for (int j = 0; j < inputItemList.Length; j++)
		{
			if (_objFocused == null)
			{
				_iIndexInParent = j;
			}
			inputItemList[j].Visit((IBoxTreeVisitor)(object)this);
		}
		if (_objFocused == null)
		{
			_ibtParent = _ibtParentParent;
			_ibtParentParent = ibtParentParent;
			_iIndexInParent = _iIndexInParentParent;
			_iIndexInParentParent = iIndexInParentParent;
		}
	}

	public void VisitAssign(IBoxTreeAssign ibta)
	{
		RecordSelectedItem((INWLItem)(object)ibta);
		bool flag = false;
		if (_objFocused == null && ((INWLItem)ibta).Id == _idFocused)
		{
			if (_lTypeFocused == 87960930222080L)
			{
				flag = true;
			}
			else
			{
				SetFocusedObject(ibta);
			}
		}
		IBoxTree ibtParent = _ibtParent;
		IBoxTree ibtParentParent = _ibtParentParent;
		int iIndexInParentParent = _iIndexInParentParent;
		if (_objFocused == null)
		{
			_ibtParentParent = _ibtParent;
			_iIndexInParentParent = _iIndexInParent;
		}
		IOperand[] list = ibta.Outputs.List;
		for (int i = 0; i < list.Length; i++)
		{
			IOperand val = list[i];
			RecordSelectedItem((INWLItem)(object)val);
			if (_objFocused == null && val != null && ((INWLItem)val).Id == _idFocused)
			{
				SetFocusedObject(val);
				_iIndexInParent = i;
				_ibtParent = (IBoxTree)(object)ibta;
			}
		}
		if (_objFocused == null)
		{
			_ibtParent = (IBoxTree)(object)ibta;
			_iIndexInParent = 0;
		}
		ibta.RValue.Visit((IBoxTreeVisitor)(object)this);
		if (_objFocused == null)
		{
			_ibtParent = _ibtParentParent;
			_ibtParentParent = ibtParentParent;
			_iIndexInParent = _iIndexInParentParent;
			_iIndexInParentParent = iIndexInParentParent;
		}
		if (flag)
		{
			SetFocusedObject(ibta.RValue);
			_ibtParent = (IBoxTree)(object)ibta;
			_ibtParentParent = ibtParent;
			_iIndexInParent = 0;
			_iIndexInParentParent = 0;
		}
	}

	public void VisitDemux(IBoxTreeDemux ibtdm)
	{
		RecordSelectedItem((INWLItem)(object)ibtdm);
		if (_objFocused == null && ((INWLItem)ibtdm).Id == _idFocused)
		{
			SetFocusedObject(ibtdm);
		}
		IBoxTree ibtParentParent = _ibtParentParent;
		int iIndexInParentParent = _iIndexInParentParent;
		if (_objFocused == null)
		{
			_ibtParentParent = _ibtParent;
			_iIndexInParentParent = _iIndexInParent;
		}
		if (_objFocused == null)
		{
			_ibtParent = (IBoxTree)(object)ibtdm;
			_iIndexInParent = 0;
		}
		if (ibtdm.Input != null)
		{
			ibtdm.Input.Visit((IBoxTreeVisitor)(object)this);
		}
		if (_objFocused == null)
		{
			_ibtParent = _ibtParentParent;
			_ibtParentParent = ibtParentParent;
			_iIndexInParent = _iIndexInParentParent;
			_iIndexInParentParent = iIndexInParentParent;
		}
	}

	public void VisitMux(IBoxTreeMux ibtm)
	{
	}

	private void SetFocusedObject(object objectToFocus)
	{
		_objFocused = objectToFocus;
		InParallelBranch = _bInParallelBranchInternal;
	}

	public void Visit(IBoxTreeTerminator ibtt)
	{
		RecordSelectedItem((INWLItem)(object)ibtt);
		if (_objFocused == null && ibtt != null && ibtt.Input == null && ((INWLItem)ibtt).Id == _idFocused)
		{
			SetFocusedObject(ibtt);
		}
	}

	public void Visit(IBoxTreeParallel ibtp)
	{
		RecordSelectedItem((INWLItem)(object)ibtp);
		IBoxTree ibtParent = _ibtParent;
		IBoxTree ibtParentParent = _ibtParentParent;
		int iIndexInParent = _iIndexInParent;
		int iIndexInParentParent = _iIndexInParentParent;
		_bInParallelBranchInternal = true;
		if (_objFocused == null && ibtp != null && ((INWLItem)ibtp).Id == _idFocused)
		{
			SetFocusedObject(ibtp);
		}
		for (int i = 0; i < ibtp.Trees.Length; i++)
		{
			IBoxTree tree = ibtp.GetTree(i);
			if (_objFocused == null)
			{
				_ibtParent = (IBoxTree)(object)ibtp;
				_ibtParentParent = ibtParent;
				_iIndexInParentParent = iIndexInParent;
				_iIndexInParent = i;
			}
			tree.Visit((IBoxTreeVisitor)(object)this);
		}
		_bInParallelBranchInternal = false;
		if (_objFocused == null)
		{
			_iIndexInParent = -1;
		}
		if (ibtp.Input != null)
		{
			ibtp.Input.Visit((IBoxTreeVisitor)(object)this);
		}
		if (_objFocused == null)
		{
			_ibtParent = _ibtParentParent;
			_ibtParentParent = ibtParentParent;
			_iIndexInParent = iIndexInParent;
			_iIndexInParentParent = iIndexInParentParent;
		}
	}
}
