using System.ComponentModel;
using System.ComponentModel.Design;
using System.Drawing;

namespace Inovance.InoPro.InoControls;

internal class HeadlineGroupBoxActionList : DesignerActionList
{
	public bool Collapsed
	{
		get
		{
			return ((HeadlineGroupBox)base.Component).Collapsed;
		}
		set
		{
			TypeDescriptor.GetProperties(base.Component)["Collapsed"].SetValue(base.Component, value);
		}
	}

	public bool Collapsible
	{
		get
		{
			return ((HeadlineGroupBox)base.Component).Collapsible;
		}
		set
		{
			TypeDescriptor.GetProperties(base.Component)["Collapsible"].SetValue(base.Component, value);
		}
	}

	public Font HeaderFont
	{
		get
		{
			return ((HeadlineGroupBox)base.Component).HeaderFont;
		}
		set
		{
			TypeDescriptor.GetProperties(base.Component)["HeaderFont"].SetValue(base.Component, value);
		}
	}

	public string HeaderTooltip
	{
		get
		{
			return ((HeadlineGroupBox)base.Component).HeaderTooltip;
		}
		set
		{
			TypeDescriptor.GetProperties(base.Component)["HeaderTooltip"].SetValue(base.Component, value);
		}
	}

	public int HeaderTooltipAutoPopDelay
	{
		get
		{
			return ((HeadlineGroupBox)base.Component).HeaderTooltipAutoPopDelay;
		}
		set
		{
			TypeDescriptor.GetProperties(base.Component)["HeaderTooltipAutoPopDelay"].SetValue(base.Component, value);
		}
	}

	public int HeaderTooltipDelay
	{
		get
		{
			return ((HeadlineGroupBox)base.Component).HeaderTooltipDelay;
		}
		set
		{
			TypeDescriptor.GetProperties(base.Component)["HeaderTooltipDelay"].SetValue(base.Component, value);
		}
	}

	public string Title
	{
		get
		{
			return ((HeadlineGroupBox)base.Component).Text;
		}
		set
		{
			TypeDescriptor.GetProperties(base.Component)["Text"].SetValue(base.Component, value);
		}
	}

	public HeadlineGroupBoxActionList(IComponent component)
		: base(component)
	{
	}

	public override DesignerActionItemCollection GetSortedActionItems()
	{
		return new DesignerActionItemCollection
		{
			new DesignerActionHeaderItem("General Settings", "General"),
			new DesignerActionPropertyItem("Title", "Header Text", "General"),
			new DesignerActionPropertyItem("HeaderFont", "Header Font", "General"),
			new DesignerActionPropertyItem("Collapsible", "Collapsible", "General"),
			new DesignerActionPropertyItem("Collapsed", "Collapsed", "General"),
			new DesignerActionHeaderItem("Tooltip Settings", "Tooltip"),
			new DesignerActionPropertyItem("HeaderTooltip", "Header Tooltip", "Tooltip"),
			new DesignerActionPropertyItem("HeaderTooltipDelay", "Tooltip Delay (ms)", "Tooltip"),
			new DesignerActionPropertyItem("HeaderTooltipAutoPopDelay", "Tooltip AutoPopDelay (ms)", "Tooltip")
		};
	}
}
