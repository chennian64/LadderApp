using System;
using System.Drawing;
using System.Windows.Forms;
using _3S.CoDeSys.Core.LanguageModel;
using _3S.CoDeSys.NWLObject;
using _3S.CoDeSys.ToolBox;

namespace _3S.CoDeSys.NWLEditor;

internal class NWLMainConnectorCell : AbstractNWLConnectorCell
{
	public bool AcceptsParallelContact { get; set; }

	public override bool CanDelete
	{
		get
		{
			return Ad.IsSafetyEditor;
		}
		set
		{
		}
	}

	public NWLMainConnectorCell(long lItemId)
		: base(lItemId)
	{
	}

	protected override void OnPaintCellLayer(PaintEventArgs e)
	{
		base.OnPaintCellLayer(e);
		Color baseColor = (base.Selected ? Color.FromArgb(247, 226, 234) : base.BackColor);
		Color color = (base.Selected ? ControlPaint.Dark(baseColor) : base.ForeColor);
		Color color2 = (base.Selected ? ControlPaint.Dark(baseColor) : base.ForeColor);
		int num = base.AbsoluteBounds.Top + base.AbsoluteBounds.Height / 2;
		Pen anyPen = PaintObjects.GetAnyPen(color, 1);
		int iWidth = 1;
		if (_cellValue.HasValue)
		{
			iWidth = 3;
			if (_online.FlowState == FlowControlState.FlowNotReached)
			{
				color2 = Color.Gray;
				color = Color.Gray;
			}
			else if (_online.FlowState == FlowControlState.Monitored || _online.FlowState == FlowControlState.FlowReached)
			{
				if (_cellValue == 0)
				{
					color2 = Color.Black;
					color = Color.Blue;
				}
				else
				{
					color2 = Color.Blue;
					color = Color.Black;
				}
			}
		}
		if (base.Negation)
		{
			Pen anyPen2 = PaintObjects.GetAnyPen(color2, iWidth);
			Pen anyPen3 = PaintObjects.GetAnyPen(color, iWidth);
			e.Graphics.DrawLine(anyPen2, base.AbsoluteBounds.Left, num, base.AbsoluteBounds.Left + base.AbsoluteBounds.Width / 2, num);
			e.Graphics.DrawLine(anyPen3, base.AbsoluteBounds.Left + base.AbsoluteBounds.Width / 2, num, base.AbsoluteBounds.Right, num);
		}
		else if (!_cellValue.HasValue && base.Width > 10)
		{
			e.Graphics.DrawLine(anyPen, base.AbsoluteBounds.Left + base.AbsoluteBounds.Width / 2, num - 1, base.AbsoluteBounds.Left + base.AbsoluteBounds.Width / 2, num + 1);
		}
	}

	public override bool AcceptDropAt(object o, Pos pos)
	{
		//IL_026e: Unknown result type (might be due to invalid IL or missing references)
		//IL_0275: Invalid comparison between Unknown and I4
		//IL_027f: Unknown result type (might be due to invalid IL or missing references)
		//IL_0292: Unknown result type (might be due to invalid IL or missing references)
		if (o != null)
		{
			NWLEditor nWLEditor = base.Control.Parent as NWLEditor;
			IType type;
			if (o is IToolBoxItem)
			{
				if (!(o is NWLToolBoxItem nWLToolBoxItem))
				{
					return false;
				}
				if (pos == Pos.Left && base.AcceptsOperand && (nWLToolBoxItem == NWLToolBoxItem.Contact || nWLToolBoxItem == NWLToolBoxItem.ContactNegated))
				{
					return true;
				}
				if (pos == Pos.Left && base.AcceptsBox && nWLToolBoxItem.IsBox)
				{
					return true;
				}
				if (pos == Pos.Right && base.AcceptsAssignment && (nWLToolBoxItem == NWLToolBoxItem.Coil || nWLToolBoxItem == NWLToolBoxItem.CoilSet || nWLToolBoxItem == NWLToolBoxItem.CoilReset || nWLToolBoxItem == NWLToolBoxItem.Assignment))
				{
					return true;
				}
				if (pos == Pos.Right && nWLToolBoxItem == NWLToolBoxItem.Jump && base.AcceptsJump)
				{
					return true;
				}
				if (pos == Pos.Right && nWLToolBoxItem == NWLToolBoxItem.Return && base.AcceptsReturn)
				{
					return true;
				}
				if (pos == Pos.Inside && base.AcceptsBranch && (nWLToolBoxItem == NWLToolBoxItem.Branch || nWLToolBoxItem == NWLToolBoxItem.LDBranch) && !(base.TopLevelParent as NWLNetworkCell).ReadOnly && base.AbsoluteBounds.Width > 10)
				{
					return true;
				}
				if (pos == Pos.Inside && o == NWLToolBoxItem.LDBranchPoint)
				{
					NWLCurrentSelection nWLCurrentSelection = null;
					if (nWLEditor != null)
					{
						nWLCurrentSelection = nWLEditor.BranchStartPoint;
						if (nWLCurrentSelection == null)
						{
							return true;
						}
						if (nWLCurrentSelection.Parent != null)
						{
							if (nWLCurrentSelection.WorkObject is IBoxTreeOperand && nWLCurrentSelection.PositionOfFocusedElement == Pos.Left)
							{
								return base.PossibleEndPoint;
							}
							if (((INWLItem)nWLCurrentSelection.Parent).Id == _nItemId)
							{
								return false;
							}
							return base.PossibleEndPoint;
						}
						if (!base.PossibleEndPoint)
						{
							return false;
						}
						if (base.AcceptsBranchEnd)
						{
							return true;
						}
					}
				}
			}
			else if (o is IBoxTree)
			{
				IBoxTree val = (IBoxTree)((o is IBoxTree) ? o : null);
				if (val is IBoxTreeOperand)
				{
					IBoxTreeOperand val2 = (IBoxTreeOperand)(object)((val is IBoxTreeOperand) ? val : null);
					if (pos == Pos.Left && val2 != null && string.Compare(val2.Operand.Type, "BOOL", StringComparison.OrdinalIgnoreCase) == 0)
					{
						return true;
					}
					if (pos == Pos.Right && val2 != null && string.Compare(val2.Operand.Type, "BOOL", StringComparison.OrdinalIgnoreCase) == 0)
					{
						return true;
					}
				}
				else if (val is IBoxTreeBox && pos == Pos.Left)
				{
					return true;
				}
			}
			else if (o is IOperand)
			{
				IOperand val3 = (IOperand)((o is IOperand) ? o : null);
				if (pos == Pos.Left && !val3.Flags.Jump && !val3.Flags.Return)
				{
					return true;
				}
				if (pos == Pos.Right)
				{
					return true;
				}
			}
			else if (o is string && !string.IsNullOrEmpty(Common.GetVariableToDeclare(nWLEditor?.ObjectGuid ?? Guid.Empty, o as string, out type)) && type != null)
			{
				if ((int)type.Class == 28)
				{
					if (pos == Pos.Left)
					{
						return true;
					}
				}
				else if ((int)type.Class == 0 && (pos == Pos.Left || pos == Pos.Right) && nWLEditor != null && (int)nWLEditor.View == 0)
				{
					return true;
				}
			}
		}
		return false;
	}
}
