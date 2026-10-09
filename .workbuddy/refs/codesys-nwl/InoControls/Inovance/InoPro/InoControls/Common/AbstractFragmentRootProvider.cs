using System.Runtime.InteropServices;
using System.Windows;
using System.Windows.Automation.Provider;

namespace Inovance.InoPro.InoControls.Common;

[ComVisible(true)]
public abstract class AbstractFragmentRootProvider : AbstractFragmentProvider, IRawElementProviderFragmentRoot, IRawElementProviderFragment, IRawElementProviderSimple
{
	public override Rect BoundingRectangle => default(Rect);

	public AbstractFragmentRootProvider()
		: base(null, null)
	{
		_fragmentRoot = this;
	}

	public virtual IRawElementProviderFragment ElementProviderFromPoint(double x, double y)
	{
		return null;
	}

	public virtual IRawElementProviderFragment GetFocus()
	{
		return null;
	}

	public override int[] GetRuntimeId()
	{
		return null;
	}
}
