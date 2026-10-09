using System;
using System.Drawing;
using _3S.CoDeSys.Utilities;

namespace Inovance.InoPro.InoControls;

internal class ExtensionManager
{
	private LList<ExtensionManagerEntry> _extensionList = new LList<ExtensionManagerEntry>();

	public TextAreaExtension[] Extensions
	{
		get
		{
			TextAreaExtension[] array = new TextAreaExtension[_extensionList.Count];
			for (int i = 0; i < _extensionList.Count; i++)
			{
				array[i] = _extensionList[i].Extension;
			}
			return array;
		}
	}

	public void AddExtension(int nLayer, TextAreaExtension extension)
	{
		ExtensionManagerEntry item = new ExtensionManagerEntry(nLayer, extension);
		for (int i = 0; i < _extensionList.Count; i++)
		{
			int layer = _extensionList[i].Layer;
			if (nLayer < layer)
			{
				_extensionList.Insert(i, item);
				return;
			}
		}
		_extensionList.Add(item);
	}

	public string GetToolTipText(int x, int y)
	{
		foreach (ExtensionManagerEntry extension in _extensionList)
		{
			string toolTipText = extension.Extension.GetToolTipText(x, y);
			if (toolTipText != null)
			{
				return toolTipText;
			}
		}
		return null;
	}

	public void PaintInvalidLine(Graphics g, int nScreenLine, int y)
	{
		foreach (ExtensionManagerEntry extension in _extensionList)
		{
			try
			{
				extension.Extension.PaintInvalidLine(g, nScreenLine, y);
			}
			catch (Exception)
			{
			}
		}
	}

	public void PaintValidLine(Graphics g, int nScreenLine, int nPhysicalLine, int nStart, int nEnd, int y)
	{
		foreach (ExtensionManagerEntry extension in _extensionList)
		{
			try
			{
				extension.Extension.PaintValidLine(g, nScreenLine, nPhysicalLine, nStart, nEnd, y);
			}
			catch (Exception)
			{
			}
		}
	}

	public void RemoveExtension(TextAreaExtension extension)
	{
		for (int i = 0; i < _extensionList.Count; i++)
		{
			if (_extensionList[i].Extension == extension)
			{
				_extensionList.RemoveAt(i);
				break;
			}
		}
	}
}
