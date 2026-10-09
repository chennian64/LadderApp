#define DEBUG
using System;
using System.Diagnostics;
using _3S.CoDeSys.Controls.Controls;
using _3S.CoDeSys.Core.Printing;
using _3S.CoDeSys.SFCObject;
using _3S.CoDeSys.Utilities;

namespace _3S.CoDeSys.SFCEditor;

internal class SFCPrintPainter : IPrintPainterEx
{
	private SFCGfxAdapter _adapter;

	private SFCEditor _editor;

	private GfxEdPrint _print;

	private bool _bAdjusted;

	private int _nPage;

	private int _nHorzPages;

	private int _nVertPages;

	public SFCPrintPainter(SFCGfxAdapter adapter, SFCEditor editor)
	{
		if (adapter == null)
		{
			throw new ArgumentNullException("adapter");
		}
		_adapter = adapter;
		_editor = editor;
		_print = new GfxEdPrint(adapter.Control);
	}

	public bool PrintPage(IPrintContext ctx, out int nConsumedHeight)
	{
		Adjust(ctx);
		bool result = _print.PrintPage(ctx.Graphics, ctx.ThisPageRect, out nConsumedHeight);
		_nPage++;
		return result;
	}

	private void Adjust(IPrintContext ctx)
	{
		if (!_bAdjusted)
		{
			ISFCImplementationObject implementation = _adapter.Implementation;
			SFCCellGenerator sFCCellGenerator = new SFCCellGenerator(_adapter, null, null);
			_adapter.ClearCells();
			((ISFCElement)implementation.Root).Accept((ISFCElementVisitor)(object)sFCCellGenerator);
			LDictionary<long, SFCTextInfoCell> macroTitles = sFCCellGenerator.MacroTitles;
			SFCCellLayouter sFCCellLayouter = new SFCCellLayouter(_editor.ProjectHandle, _editor.ObjectGuid, _adapter, ctx, bReadOnly: true);
			((ISFCElement)implementation.Root).Accept((ISFCElementVisitor)(object)sFCCellLayouter);
			PrintMacros(sFCCellLayouter, macroTitles);
			_print.GetPageCount(ctx.ThisPageRect, ctx.FullPageRect, out _nHorzPages, out _nVertPages);
			_bAdjusted = true;
		}
	}

	private void PrintMacros(SFCCellLayouter sfcLayouter, LDictionary<long, SFCTextInfoCell> macroTitles)
	{
		Debug.Assert(sfcLayouter != null);
		ISFCMacro[] macros = sfcLayouter.Macros;
		if (macros == null)
		{
			return;
		}
		Debug.Assert(macroTitles != null);
		ISFCMacro[] array = macros;
		foreach (ISFCMacro val in array)
		{
			SFCTextInfoCell textInfoCell = macroTitles[((ISFCItem)val).Id];
			sfcLayouter.ExpandMacro(val, textInfoCell);
			if (sfcLayouter.Macros != null)
			{
				PrintMacros(sfcLayouter, macroTitles);
			}
		}
	}
}
