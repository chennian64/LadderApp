using System;
using System.Drawing;
using System.Linq;

namespace _3S.CoDeSys.NWLEditor;

internal class NamedPinGroup : AbstractPinGroup, ICollapsiblePinGroup
{
	private GroupState _state;

	private NWLPinGroupCell _pinGroupCell;

	private string _stName;

	public NWLPinGroupCell PinGroupCell
	{
		get
		{
			return _pinGroupCell;
		}
		set
		{
			_pinGroupCell = value;
		}
	}

	public override int TotalHeight
	{
		get
		{
			if (_state == GroupState.Collapsed)
			{
				return 0;
			}
			return base.TotalHeight;
		}
	}

	public override int TotalWidth
	{
		get
		{
			if (_state == GroupState.Collapsed)
			{
				return 0;
			}
			return base.TotalWidth;
		}
	}

	public override GroupState State => _state;

	public override Rectangle BoundingBoxNames
	{
		get
		{
			if (_state == GroupState.Collapsed)
			{
				return _pinGroupCell.GroupNameTextCell.Bounds;
			}
			Rectangle rectangle = base.BoundingBoxNames;
			if (_pinGroupCell != null && _pinGroupCell.GroupNameTextCell != null)
			{
				rectangle = Rectangle.Union(rectangle, _pinGroupCell.GroupNameTextCell.Bounds);
			}
			return rectangle;
		}
	}

	public override Rectangle BoundingBoxOverall
	{
		get
		{
			if (_pinGroupCell != null)
			{
				return _pinGroupCell.Bounds;
			}
			return Rectangle.Empty;
		}
	}

	public override string Name => _stName;

	public bool CollapseEnabled => !base.OutputPins.Any((OutputPin pin) => pin.MainOutputPin);

	public event EventHandler<BoxPinGroupEventArgs> StateToggled;

	public NamedPinGroup(string stName, long lIdBox)
	{
		_stName = stName;
		_lIdBox = lIdBox;
	}

	public void ToggleState()
	{
		if (_state == GroupState.Collapsed)
		{
			_state = GroupState.Expanded;
		}
		else if (CollapseEnabled)
		{
			_state = GroupState.Collapsed;
		}
		if (this.StateToggled != null)
		{
			this.StateToggled(this, new BoxPinGroupEventArgs(_lIdBox, _stName, _state));
		}
	}

	public void SetState(GroupState state)
	{
		_state = state;
	}
}
