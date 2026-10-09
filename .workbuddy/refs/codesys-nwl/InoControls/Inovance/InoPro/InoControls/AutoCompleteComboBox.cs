using System;
using System.Windows.Forms;
using _3S.CoDeSys.Utilities;

namespace Inovance.InoPro.InoControls;

public class AutoCompleteComboBox : ComboBox, IMessageFilter
{
	private bool _bIgnoreTextChangedEvent;

	private WeakMulticastDelegate _ehAcceptEdit;

	private WeakMulticastDelegate _ehCancelEdit;

	public event EventHandler AcceptEdit
	{
		add
		{
			_ehAcceptEdit = WeakMulticastDelegate.CombineUnique(_ehAcceptEdit, value);
		}
		remove
		{
			_ehAcceptEdit = WeakMulticastDelegate.Remove(_ehAcceptEdit, value);
		}
	}

	public event EventHandler CancelEdit
	{
		add
		{
			_ehCancelEdit = WeakMulticastDelegate.CombineUnique(_ehCancelEdit, value);
		}
		remove
		{
			_ehCancelEdit = WeakMulticastDelegate.Remove(_ehCancelEdit, value);
		}
	}

	public AutoCompleteComboBox()
	{
		Application.AddMessageFilter(this);
	}

	public int AddToPickList(object item)
	{
		if (item == null)
		{
			throw new ArgumentNullException("item");
		}
		int num = FindStringExact(item.ToString());
		if (num >= 0)
		{
			return num;
		}
		return base.Items.Add(item);
	}

	protected virtual void OnAcceptEdit(EventArgs e)
	{
		if (_ehAcceptEdit != null)
		{
			object[] args = new object[2] { this, e };
			_ehAcceptEdit.Invoke(args);
		}
	}

	protected virtual void OnCancelEdit(EventArgs e)
	{
		if (_ehCancelEdit != null)
		{
			object[] args = new object[2] { this, e };
			_ehCancelEdit.Invoke(args);
		}
	}

	protected override void OnHandleDestroyed(EventArgs e)
	{
		Application.RemoveMessageFilter(this);
		base.OnHandleDestroyed(e);
	}

	protected override void OnKeyDown(KeyEventArgs e)
	{
		_bIgnoreTextChangedEvent = e.KeyCode == Keys.Back || e.KeyCode == Keys.Delete;
		base.OnKeyDown(e);
	}

	protected override void OnTextChanged(EventArgs e)
	{
		if (!_bIgnoreTextChangedEvent)
		{
			try
			{
				_bIgnoreTextChangedEvent = true;
				string text = Text;
				int num = FindString(text);
				if (num >= 0)
				{
					SelectedIndex = num;
					Select(text.Length, Text.Length);
				}
			}
			finally
			{
				_bIgnoreTextChangedEvent = false;
			}
		}
		base.OnTextChanged(e);
	}

	public bool PreFilterMessage(ref Message m)
	{
		if (!base.IsDisposed && m.Msg == 256 && m.HWnd == base.Handle)
		{
			switch ((Keys)((int)m.WParam.ToInt64() & 0xFFFF))
			{
			case Keys.Return:
				OnAcceptEdit(EventArgs.Empty);
				return true;
			case Keys.Escape:
				OnCancelEdit(EventArgs.Empty);
				return true;
			}
		}
		return false;
	}
}
