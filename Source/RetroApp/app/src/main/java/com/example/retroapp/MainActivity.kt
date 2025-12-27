package com.example.helloworld

import androidx.appcompat.app.AppCompatActivity
import android.os.Bundle
import android.widget.Button
import android.widget.Toast

class MainActivity : AppCompatActivity() {
    override fun onCreate(savedInstanceState: Bundle?) {
        super.onCreate(savedInstanceState)
        setContentView(R.layout.activity_main)

        val okButton = findViewById<Button>(R.id.ok_button)
        okButton.setOnClickListener {
            Toast.makeText(this, "OK pressed!", Toast.LENGTH_SHORT).show()
        }
    }
}
