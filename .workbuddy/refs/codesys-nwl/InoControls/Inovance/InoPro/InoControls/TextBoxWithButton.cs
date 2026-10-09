using System;
using System.Drawing;
using System.Windows.Forms;

namespace Inovance.InoPro.InoControls;

public class TextBoxWithButton : UserControl
{
	private Button _button;

	private TextBox _textBox;

	public Button Button => _button;

	public TextBox TextBox => _textBox;

	public TextBoxWithButton()
	{
		InitializeComponent();
	}

	private void InitializeComponent()
	{
		this._textBox = new System.Windows.Forms.TextBox();
		this._button = new System.Windows.Forms.Button();
		base.SuspendLayout();
		this._textBox.Name = "_textBox";
		this._textBox.Size = new System.Drawing.Size(152, 20);
		this._textBox.TabIndex = 0;
		this._textBox.Text = "";
		this._textBox.SizeChanged += new System.EventHandler(OnTextBoxSizeChanged);
		this._button.FlatStyle = System.Windows.Forms.FlatStyle.System;
		this._button.Location = new System.Drawing.Point(152, 0);
		this._button.Name = "_button";
		this._button.Size = new System.Drawing.Size(32, 20);
		this._button.TabIndex = 1;
		this._button.Text = "...";
		System.Windows.Forms.Control[] controls = new System.Windows.Forms.Control[2] { this._button, this._textBox };
		base.Controls.AddRange(controls);
		base.Name = "TextBoxWithButton";
		base.Size = new System.Drawing.Size(184, 20);
		base.ResumeLayout(false);
	}

	protected override void OnSizeChanged(EventArgs e)
	{
		base.OnSizeChanged(e);
		_textBox.Width = base.Width - _button.Width;
		_button.Left = base.Width - _button.Width;
	}

	private void OnTextBoxSizeChanged(object sender, EventArgs e)
	{
		base.Height = _textBox.Height;
		_button.Height = _textBox.Height;
	}
}
