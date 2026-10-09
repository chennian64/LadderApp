using System;
using System.Drawing;
using _3S.CoDeSys.Controls.Controls;
using _3S.CoDeSys.Core.Printing;
using _3S.CoDeSys.NWLObject;

namespace _3S.CoDeSys.NWLEditor;

internal abstract class AbstractNWLPrintPainter : IPrintPainterEx
{
	private GfxEdControl _control;

	private GfxEdPrintNWL _print;

	private int _nPage;

	private INWLImplementationObject _impl;

	private NWLEditor _editor;

	private GfxCellCollection _cells;

	private int _nMaxWidth;

	public int Page => _nPage;

	public GfxCellCollection Cells => _cells;

	public int MaxWidth => _nMaxWidth;

	public AbstractNWLPrintPainter(INWLImplementationObject impl, NWLEditor editor)
	{
		_impl = impl;
		_editor = editor;
	}

	public bool PrintPage(IPrintContext ctx, out int nConsumedHeight)
	{
		if (_control == null)
		{
			_control = new GfxEdControl();
			_editor.UpdateEditorContent(_impl, null, _control, -1, (NetworkOperation)0, ctx.ThisPageRect.Width, ctx.ThisPageRect.Width, ctx.Graphics, bPrint: true, bMarkEverythingAsChanged: false);
			_print = new GfxEdPrintNWL(_control);
			_cells = _control.Cells;
			ProcessNetworks(_cells);
		}
		bool num = PrintPage(ctx, _print, out nConsumedHeight);
		_nPage++;
		if (!num && _control != null)
		{
			_control.Dispose();
			_control = null;
		}
		return num;
	}

	protected abstract bool PrintPage(IPrintContext ctx, GfxEdPrintNWL print, out int nConsumedHeight);

	protected virtual int ProcessNetworks(GfxCellCollection cells)
	{
		for (int i = 0; i < cells.Count; i++)
		{
			GfxCell gfxCell = cells[i];
			GfxCellCollection cells2 = gfxCell.Cells;
			int num = gfxCell.Width;
			for (int j = 0; j < cells2.Count; j++)
			{
				if (cells2[j].Right > num && cells2[j].Size != Size.Empty)
				{
					num = cells2[j].Right;
				}
			}
			if (num > gfxCell.Width)
			{
				gfxCell.Width = num;
			}
			_nMaxWidth = Math.Max(num, _nMaxWidth);
		}
		return _nMaxWidth;
	}
}
