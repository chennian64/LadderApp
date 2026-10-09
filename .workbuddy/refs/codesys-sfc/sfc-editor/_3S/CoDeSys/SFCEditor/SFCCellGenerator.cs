using System;
using System.Drawing;
using _3S.CoDeSys.CommonUtility.GenericValue;
using _3S.CoDeSys.Controls.Controls;
using _3S.CoDeSys.SFCObject;
using _3S.CoDeSys.Utilities;

namespace _3S.CoDeSys.SFCEditor;

internal class SFCCellGenerator : ISFCElementVisitor
{
	private SFCGfxAdapter _adapter;

	private EventHandler<GfxCellTextChangedEventArgs> _ehTextChanged;

	private EventHandler _ehDblClick;

	private ISFCElementFactory2 _factory;

	private LDictionary<long, SFCTextInfoCell> _macroTitles;

	public LDictionary<long, SFCTextInfoCell> MacroTitles => _macroTitles;

	public SFCCellGenerator(SFCGfxAdapter adapter, EventHandler<GfxCellTextChangedEventArgs> ehTextChanged, EventHandler ehDblClick)
	{
		_adapter = adapter;
		_ehTextChanged = ehTextChanged;
		_ehDblClick = ehDblClick;
		_factory = APEnvironment.CreateSFCElementFactory();
	}

	protected void AddElementPropertyCells(SFCCell cell, ISFCElement element)
	{
		ISFCAttribute[] attributes = ((ISFCAttributeContainer)element).Attributes;
		foreach (ISFCAttribute val in attributes)
		{
			if (OptionsHelper.GetShowPropertyValue(_factory.GetElementClassKey(element), val.AttributeId))
			{
				SFCPropertyTextCell sFCPropertyTextCell = new SFCPropertyTextCell(_adapter);
				if (val.Value is IEnumValue)
				{
					IGenericValue value = val.Value;
					IEnumValue val2 = (IEnumValue)(object)((value is IEnumValue) ? value : null);
					sFCPropertyTextCell.Text = ((IEnumValueBase)val2).GetDisplayIdentifier(val2.LongValue);
				}
				else
				{
					sFCPropertyTextCell.Text = val.Value.SymbolicValue;
				}
				sFCPropertyTextCell.Tag = _adapter.Implementation.IDVOID;
				sFCPropertyTextCell.AttributeGuid = val.AttributeId;
				sFCPropertyTextCell.Attributes = _adapter.PropertyTextAttrs;
				sFCPropertyTextCell.Alignment = StringAlignment.Near;
				ISFCAttributeDescription attributeDescription = _adapter.Implementation.GetAttributeDescription(val.AttributeId);
				ISFCAttributeDescription3 val3 = (ISFCAttributeDescription3)(object)((attributeDescription is ISFCAttributeDescription3) ? attributeDescription : null);
				if (val3 != null && val3.MultiLineEdit)
				{
					sFCPropertyTextCell.LineAlignment = StringAlignment.Near;
				}
				sFCPropertyTextCell.LocalEnabled = false;
				cell.Cells.Add(sFCPropertyTextCell);
				if (OptionsHelper.GetShowPropertyName(_factory.GetElementClassKey(element), val.AttributeId))
				{
					ISFCAttributeDescription attributeDescription2 = _adapter.Implementation.GetAttributeDescription(val.AttributeId);
					sFCPropertyTextCell.PropertyName = attributeDescription2.Title;
				}
			}
		}
	}

	protected void AddMonitoringValueCells(SFCCell cell, ISFCStep sfcstep)
	{
		if (OptionsHelper.ShowOnlineStepTime)
		{
			SFCMonitoringTextCell sFCMonitoringTextCell = new SFCMonitoringTextCell(_adapter);
			sFCMonitoringTextCell.Tag = _adapter.Implementation.IDVOID;
			sFCMonitoringTextCell.Attributes = _adapter.OperandTextAttrs;
			sFCMonitoringTextCell.Alignment = StringAlignment.Near;
			sFCMonitoringTextCell.LocalEnabled = false;
			sFCMonitoringTextCell.Expression = _adapter.GetNeutralString((ISFCItem)(object)sfcstep, ((ISFCElement)sfcstep).VariableName) + ".t";
			cell.Cells.Add(sFCMonitoringTextCell);
		}
	}

	public void VisitSegment(ISFCSegment sfcsegment)
	{
		for (int i = 0; i < sfcsegment.ElementCount; i++)
		{
			((ISFCElement)sfcsegment.GetElement(i)).Accept((ISFCElementVisitor)(object)this);
		}
	}

	public void VisitBranch(ISFCBranch sfcbranch)
	{
		SFCBranchCell sFCBranchCell = new SFCBranchCell(_adapter);
		sFCBranchCell.Tag = ((ISFCItem)sfcbranch).Id;
		sFCBranchCell.Attributes = _adapter.ConnectionAttrs;
		if (_ehDblClick != null)
		{
			sFCBranchCell.DoubleClick += _ehDblClick;
		}
		_adapter.AddCell(sFCBranchCell);
		SFCTextCell sFCTextCell = new SFCBranchTextCell(_adapter);
		sFCTextCell.Text = ((ISFCElement)sfcbranch).Name.Value.Value;
		sFCTextCell.Tag = ((ISFCItem)((ISFCElement)sfcbranch).Name).Id;
		sFCTextCell.Attributes = _adapter.OperandTextAttrs;
		sFCTextCell.Alignment = StringAlignment.Near;
		if (_ehTextChanged != null)
		{
			sFCTextCell.TextChanged += _ehTextChanged;
		}
		_adapter.AddCell(sFCBranchCell, sFCTextCell);
		AddElementPropertyCells(sFCBranchCell, (ISFCElement)(object)sfcbranch);
		for (int i = 0; i < sfcbranch.SegmentCount; i++)
		{
			((ISFCElement)sfcbranch.GetSegment(i)).Accept((ISFCElementVisitor)(object)this);
		}
		SFCBranchPostCell sFCBranchPostCell = new SFCBranchPostCell(_adapter, ((ISFCItem)sfcbranch).Id, sFCBranchCell);
		sFCBranchPostCell.Tag = ((ISFCItem)sfcbranch).Id;
		sFCBranchPostCell.Attributes = _adapter.ConnectionAttrs;
		_adapter.AddCell(sFCBranchPostCell);
	}

	public void VisitTransition(ISFCTransition sfctrans)
	{
		SFCTransitionCell sFCTransitionCell = new SFCTransitionCell(_adapter);
		sFCTransitionCell.Tag = ((ISFCItem)sfctrans).Id;
		sFCTransitionCell.Attributes = _adapter.ConnectionAttrs;
		if (_ehDblClick != null)
		{
			sFCTransitionCell.DoubleClick += _ehDblClick;
		}
		_adapter.AddCell(sFCTransitionCell);
		SFCTextCell sFCTextCell = new SFCLeftFatherTextCell(_adapter);
		sFCTextCell.Text = ((ISFCElement)sfctrans).Name.Value.Value;
		sFCTextCell.Tag = ((ISFCItem)((ISFCElement)sfctrans).Name).Id;
		sFCTextCell.FixedSize = false;
		((ISFCElement)sfctrans).Name.Value.Value.ToUpperInvariant().Trim();
		sFCTextCell.Attributes = _adapter.OperandTextAttrs;
		sFCTextCell.Alignment = StringAlignment.Near;
		if (_ehTextChanged != null)
		{
			sFCTextCell.TextChanged += _ehTextChanged;
		}
		_adapter.AddCell(sFCTransitionCell, sFCTextCell);
		AddElementPropertyCells(sFCTransitionCell, (ISFCElement)(object)sfctrans);
	}

	public void VisitJump(ISFCJump sfcjump)
	{
		SFCJumpCell sFCJumpCell = new SFCJumpCell(_adapter);
		sFCJumpCell.Tag = ((ISFCItem)sfcjump).Id;
		sFCJumpCell.Attributes = _adapter.ConnectionAttrs;
		if (_ehDblClick != null)
		{
			sFCJumpCell.DoubleClick += _ehDblClick;
		}
		_adapter.AddCell(sFCJumpCell);
		SFCTextCell sFCTextCell = new SFCLeftFatherTextCell(_adapter);
		sFCTextCell.Text = ((ISFCElement)sfcjump).Name.Value.Value;
		sFCTextCell.Tag = ((ISFCItem)((ISFCElement)sfcjump).Name).Id;
		sFCTextCell.FixedSize = false;
		sFCTextCell.Attributes = _adapter.OperandTextAttrs;
		sFCTextCell.Alignment = StringAlignment.Near;
		if (_ehTextChanged != null)
		{
			sFCTextCell.TextChanged += _ehTextChanged;
		}
		_adapter.AddCell(sFCJumpCell, sFCTextCell);
		AddElementPropertyCells(sFCJumpCell, (ISFCElement)(object)sfcjump);
	}

	public void VisitStep(ISFCStep sfcstep)
	{
		SFCStepCell sFCStepCell = new SFCStepCell(_adapter);
		sFCStepCell.Tag = ((ISFCItem)sfcstep).Id;
		sFCStepCell.Attributes = _adapter.StepBoxAttrs;
		if (_ehDblClick != null)
		{
			sFCStepCell.DoubleClick += _ehDblClick;
		}
		_adapter.AddCell(sFCStepCell);
		SFCStepTextCell sFCStepTextCell = new SFCStepTextCell(_adapter);
		sFCStepTextCell.Text = ((ISFCElement)sfcstep).Name.Value.Value;
		sFCStepTextCell.Tag = ((ISFCItem)((ISFCElement)sfcstep).Name).Id;
		sFCStepTextCell.Attributes = _adapter.StepTextAttrs;
		sFCStepTextCell.Alignment = StringAlignment.Center;
		if (_ehTextChanged != null)
		{
			sFCStepTextCell.TextChanged += _ehTextChanged;
		}
		_adapter.AddCell(sFCStepCell, sFCStepTextCell);
		SFCInternalActionCell sFCInternalActionCell = new SFCInternalActionCell(_adapter, bEntry: true);
		sFCInternalActionCell.Tag = ((ISFCItem)sfcstep.EntryAction).Id;
		sFCInternalActionCell.Attributes = _adapter.StepTextAttrs;
		if (_ehDblClick != null)
		{
			sFCInternalActionCell.DoubleClick += _ehDblClick;
		}
		_adapter.AddCell(sFCStepCell, sFCInternalActionCell);
		sFCInternalActionCell = new SFCInternalActionCell(_adapter, bEntry: false);
		sFCInternalActionCell.Tag = ((ISFCItem)sfcstep.ExitAction).Id;
		sFCInternalActionCell.Attributes = _adapter.StepTextAttrs;
		if (_ehDblClick != null)
		{
			sFCInternalActionCell.DoubleClick += _ehDblClick;
		}
		_adapter.AddCell(sFCStepCell, sFCInternalActionCell);
		AddMonitoringValueCells(sFCStepCell, sfcstep);
		AddElementPropertyCells(sFCStepCell, (ISFCElement)(object)sfcstep);
		for (int i = 0; i < sfcstep.ActionCount; i++)
		{
			((ISFCElement)sfcstep.GetActionAssociation(i)).Accept((ISFCElementVisitor)(object)this);
		}
	}

	public void VisitActionAssociation(ISFCActionAssociation sfcaa)
	{
		SFCActionCell sFCActionCell = new SFCActionCell(_adapter);
		sFCActionCell.Tag = ((ISFCItem)sfcaa).Id;
		sFCActionCell.Attributes = _adapter.StepBoxAttrs;
		if (_ehDblClick != null)
		{
			sFCActionCell.DoubleClick += _ehDblClick;
		}
		_adapter.AddCell(sFCActionCell);
		SFCTextCell sFCTextCell = new SFCQualifierTextCell(_adapter);
		sFCTextCell.Text = sfcaa.Qualifier.Value.Value;
		sFCTextCell.Tag = ((ISFCItem)sfcaa.Qualifier).Id;
		sFCTextCell.Attributes = _adapter.OperandTextAttrs;
		sFCTextCell.Alignment = StringAlignment.Near;
		if (_ehTextChanged != null)
		{
			sFCTextCell.TextChanged += _ehTextChanged;
		}
		_adapter.AddCell(sFCActionCell, sFCTextCell);
		sFCTextCell = new SFCActionTextCell(_adapter);
		sFCTextCell.Text = ((ISFCElement)sfcaa).Name.Value.Value;
		sFCTextCell.Tag = ((ISFCItem)((ISFCElement)sfcaa).Name).Id;
		sFCTextCell.Attributes = _adapter.OperandTextAttrs;
		sFCTextCell.Alignment = StringAlignment.Near;
		if (_ehTextChanged != null)
		{
			sFCTextCell.TextChanged += _ehTextChanged;
		}
		_adapter.AddCell(sFCActionCell, sFCTextCell);
		AddElementPropertyCells(sFCActionCell, (ISFCElement)(object)sfcaa);
	}

	public void VisitMacro(ISFCMacro sfcmacro)
	{
		SFCMacroCell sFCMacroCell = new SFCMacroCell(_adapter);
		sFCMacroCell.Tag = ((ISFCItem)sfcmacro).Id;
		sFCMacroCell.Attributes = _adapter.StepBoxAttrs;
		if (_ehDblClick != null)
		{
			sFCMacroCell.DoubleClick += _ehDblClick;
		}
		_adapter.AddCell(sFCMacroCell);
		SFCTextCell sFCTextCell = new SFCMacroTextCell(_adapter);
		sFCTextCell.Text = ((ISFCElement)sfcmacro).Name.Value.Value;
		sFCTextCell.Tag = ((ISFCItem)((ISFCElement)sfcmacro).Name).Id;
		sFCTextCell.Attributes = _adapter.StepTextAttrs;
		sFCTextCell.Alignment = StringAlignment.Center;
		if (_ehTextChanged != null)
		{
			sFCTextCell.TextChanged += _ehTextChanged;
		}
		_adapter.AddCell(sFCMacroCell, sFCTextCell);
		AddElementPropertyCells(sFCMacroCell, (ISFCElement)(object)sfcmacro);
		if (_adapter.PrintMode)
		{
			SFCTextInfoCell sFCTextInfoCell = new SFCTextInfoCell(_adapter);
			sFCTextInfoCell.Text = _adapter.Implementation.GetElementPath((ISFCElement)(object)sfcmacro.GetSegment(), "", "  >  ");
			sFCTextInfoCell.Tag = ((ISFCItem)((ISFCElement)sfcmacro).Name).Id;
			sFCTextInfoCell.Alignment = StringAlignment.Near;
			_adapter.Control.Cells.Add(sFCTextInfoCell);
			if (_macroTitles == null)
			{
				_macroTitles = new LDictionary<long, SFCTextInfoCell>();
			}
			_macroTitles.Add(((ISFCItem)sfcmacro).Id, sFCTextInfoCell);
			((ISFCElement)sfcmacro.GetSegment()).Accept((ISFCElementVisitor)(object)this);
		}
	}
}
