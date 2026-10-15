using System;
using System.Collections.Generic;
using System.Drawing;
using System.Windows.Forms;
using _3S.CoDeSys.Controls.Controls;
using _3S.CoDeSys.Utilities;

namespace _3S.CoDeSys.CFCEditor;

internal class CFCGfxEdControl : GfxEdControl
{
	private Rectangle? _filterRect;

	private bool _bOppressRubberline;

	private int _nBeginMultiSelection;

	private LDictionary<long, Rectangle> _padLockRectangles = new LDictionary<long, Rectangle>();

	internal bool DuringMultiSelection => _nBeginMultiSelection > 0;

	public Rectangle? FilterRect
	{
		get
		{
			return _filterRect;
		}
		set
		{
			_filterRect = value;
		}
	}

	public IDictionary<long, Rectangle> PadLockRectangles => _padLockRectangles;

	public bool OppressRubberline
	{
		get
		{
			return _bOppressRubberline;
		}
		set
		{
			_bOppressRubberline = value;
		}
	}

	public event EventHandler MultiSelectionDone;

	protected virtual void OnMultiSelectionDone(EventArgs e)
	{
		if (this.MultiSelectionDone != null)
		{
			this.MultiSelectionDone(this, e);
		}
	}

	internal void BeginMultiSelection()
	{
		_nBeginMultiSelection++;
	}

	internal void EndMultiSelection()
	{
		_nBeginMultiSelection = Math.Max(0, _nBeginMultiSelection - 1);
		if (_nBeginMultiSelection == 0)
		{
			OnMultiSelectionDone(EventArgs.Empty);
		}
	}

	protected override void OnMouseDown(MouseEventArgs e)
	{
		Point mousePosition = Control.MousePosition;
		Point pt = PointToClient(mousePosition);
		bool flag = true;
		foreach (Rectangle value in _padLockRectangles.Values)
		{
			if (value.Contains(pt))
			{
				flag = false;
			}
		}
		if (_filterRect.HasValue)
		{
			if (!_filterRect.Value.Contains(pt) && flag)
			{
				base.OnMouseDown(e);
			}
		}
		else if (flag)
		{
			base.OnMouseDown(e);
		}
	}

	protected override void OnMouseUp(MouseEventArgs e)
	{
		Point mousePosition = Control.MousePosition;
		Point pt = PointToClient(mousePosition);
		if (_filterRect.HasValue)
		{
			if (_filterRect.Value.Contains(pt))
			{
				base.OnMouseUp(new MouseEventArgs(e.Button, e.Clicks, -1, -1, e.Delta));
			}
			else
			{
				base.OnMouseUp(e);
			}
		}
		else
		{
			base.OnMouseUp(e);
		}
	}

	protected override void OnMouseMove(MouseEventArgs e)
	{
		if (_bOppressRubberline)
		{
			base.OnMouseMove(new MouseEventArgs((e.Button == MouseButtons.Left) ? MouseButtons.XButton1 : MouseButtons.None, e.Clicks, e.X, e.Y, e.Delta));
		}
		else
		{
			base.OnMouseMove(e);
		}
	}

	private void InitializeComponent()
	{
		base.SuspendLayout();
		base.Name = "CFCGfxEdControl";
		base.ResumeLayout(false);
	}
}
