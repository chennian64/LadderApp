using System.Runtime.InteropServices;
using System.Windows;
using System.Windows.Automation.Provider;

namespace Inovance.InoPro.InoControls.Common;

[ComVisible(true)]
public abstract class AbstractFragmentProvider : AbstractSimpleProvider, IRawElementProviderFragment, IRawElementProviderSimple
{
	protected IRawElementProviderFragment _fragmentParent;

	protected IRawElementProviderFragmentRoot _fragmentRoot;

	public abstract Rect BoundingRectangle { get; }

	public IRawElementProviderFragmentRoot FragmentRoot => _fragmentRoot;

	protected AbstractFragmentProvider(IRawElementProviderFragment fragmentParent, IRawElementProviderFragmentRoot fragmentRoot)
	{
		_fragmentParent = fragmentParent;
		_fragmentRoot = fragmentRoot;
	}

	public virtual IRawElementProviderSimple[] GetEmbeddedFragmentRoots()
	{
		return null;
	}

	protected virtual IRawElementProviderFragment GetFirstChild()
	{
		return null;
	}

	protected virtual IRawElementProviderFragment GetLastChild()
	{
		return null;
	}

	protected virtual IRawElementProviderFragment GetNextSibling()
	{
		return null;
	}

	protected virtual IRawElementProviderFragment GetPreviousSibling()
	{
		return null;
	}

	public abstract int[] GetRuntimeId();

	public IRawElementProviderFragment Navigate(NavigateDirection direction)
	{
		return direction switch
		{
			NavigateDirection.Parent => _fragmentParent, 
			NavigateDirection.NextSibling => GetNextSibling(), 
			NavigateDirection.PreviousSibling => GetPreviousSibling(), 
			NavigateDirection.FirstChild => GetFirstChild(), 
			NavigateDirection.LastChild => GetLastChild(), 
			_ => null, 
		};
	}

	public virtual void SetFocus()
	{
	}
}
